#ifndef CUCUMBER_EXPRESSION_PARAMETERREGISTRY_HPP
#define CUCUMBER_EXPRESSION_PARAMETERREGISTRY_HPP

#include "cucumber/cucumber-expressions/SourceLocation.hpp"
#include <any>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <typeindex>
#include <typeinfo>
#include <utility>
#include <vector>

namespace cucumber::cucumber_expressions
{
    using namespace std::literals;

    struct CustomParameterEntryParams
    {
        std::string name;
        std::string regex;
        bool useForSnippets;
    };

    struct CustomParameterEntry
    {
        CustomParameterEntry(CustomParameterEntryParams params, std::size_t localId, SourceLocation location);

        CustomParameterEntryParams params;
        std::size_t localId;
        SourceLocation location;

        bool operator==(const CustomParameterEntry& other) const;
        bool operator!=(const CustomParameterEntry& other) const;
        bool operator<(const CustomParameterEntry& other) const;
        bool operator<=(const CustomParameterEntry& other) const;
        bool operator>(const CustomParameterEntry& other) const;
        bool operator>=(const CustomParameterEntry& other) const;
    };

    struct ConversionError : std::runtime_error
    {
        using std::runtime_error::runtime_error;
    };

    template<class To>
    To StringTo(const std::string& str);

    template<>
    std::string StringTo<std::string>(const std::string& str);

    template<>
    std::int32_t StringTo<std::int32_t>(const std::string& str);

    template<>
    std::int64_t StringTo<std::int64_t>(const std::string& str);

    template<>
    float StringTo<float>(const std::string& str);

    template<>
    double StringTo<double>(const std::string& str);

    template<>
    bool StringTo<bool>(const std::string& str);

    struct ParameterType
    {
        std::string name;
        std::vector<std::string> regex;
        bool isBuiltin{ false };
        bool useForSnippets{ false };
        bool preferForRegexMatch{ false };
        SourceLocation location;
    };

    using ConvertFunctionArg = std::vector<std::optional<std::string>>;

    template<class T>
    using ConverterFunction = std::function<T(const ConvertFunctionArg&)>;

    // Type-erased converter. The stored
    // std::function returns std::any so a single non-templated map can hold
    // converters for all return types. std::any_cast is performed at the call
    // site, while the underlying storage can be shared.
    using AnyConverterFunction = std::function<std::any(const ConvertFunctionArg&)>;

    namespace detail
    {
        template<class T>
        struct ConverterValueType
        {
            using Type = T;
        };

        template<class T>
        struct ConverterValueType<std::optional<T>>
        {
            using Type = T;
        };
    }

    struct ConverterEntry
    {
        AnyConverterFunction function;
        // Converted value type with std::optional and cv stripped (e.g. Flight); used to validate step argument types.
        std::type_index valueType{ typeid(void) };
        // Exact type stored in the std::any returned by function (e.g. std::optional<Flight>); At<T>() requires an exact match.
        std::type_index resultType{ typeid(void) };
    };

    using ConverterMap = std::map<std::string, ConverterEntry, std::less<>>;

    struct ConverterTypeMismatch : std::runtime_error
    {
        ConverterTypeMismatch(const std::string& name, std::type_index registered, std::type_index requested);

        std::type_index registered;
        std::type_index requested;
    };

    struct ConverterRegistry
    {
        static ConverterMap& Instance();

        static ConverterMap& LocalInstance();

        // Redirect this DLL's active converter map to an externally owned map
        // (typically the host's). Passing nullptr restores the local map.
        static void SetInstance(ConverterMap* external);

        static void TakeSnapshot();

        static void RestoreSnapshot();

        // The optional-unwrapped value type produced by the converter for
        // `name`, or std::nullopt when no converter is registered.
        static std::optional<std::type_index> ValueType(std::string_view name);

    private:
        static ConverterMap*& ActivePtr();

        static ConverterMap& Snapshot();
    };

    // Backwards-compatible typed accessor. Wraps/unwraps std::any so existing
    // typed callers keep working, but storage is unified in ConverterRegistry.
    template<class T>
    struct ConverterTypeMap
    {
        // Proxy allowing typed insertion/lookup against the underlying any map.
        struct Proxy
        {
            explicit Proxy(ConverterMap& map);

            static ConverterEntry MakeEntry(ConverterFunction<T> func);

            void Emplace(const std::string& name, ConverterFunction<T> func);

            struct TypedAccessor
            {
                explicit TypedAccessor(const AnyConverterFunction& func);

                T operator()(const ConvertFunctionArg& args) const;

            private:
                const AnyConverterFunction* func;
            };

            // Throws ConverterTypeMismatch, rather than std::bad_any_cast on
            // invocation, when the registered converter produces another type.
            TypedAccessor At(const std::string& name);

        private:
            ConverterMap* map;
        };

        static Proxy Instance();
    };

    struct ParameterRegistry
    {
        explicit ParameterRegistry(const std::set<CustomParameterEntry, std::less<>>& customParameters);
        virtual ~ParameterRegistry() = default;

        ParameterRegistry(const ParameterRegistry&) = default;
        ParameterRegistry(ParameterRegistry&&) = default;
        ParameterRegistry& operator=(const ParameterRegistry&) = default;
        ParameterRegistry& operator=(ParameterRegistry&&) = default;

        [[nodiscard]] const std::map<std::string, const ParameterType, std::less<>>& GetParameters() const;

        [[nodiscard]] const ParameterType& Lookup(const std::string& name) const;
        [[nodiscard]] const ParameterType* LookupByRegexp(const std::string& regex) const;

        template<class T>
        void AddParameter(std::string name, std::vector<std::string> regex, ConverterFunction<T> converter,
            SourceLocation location = SourceLocation::current());

        // Used to register parameter types that were discovered without a converter attached (e.g. loaded from a plugin).
        void AddParameter(ParameterType parameter);

    private:
        void AssertParameterIsUnique(const std::string& name) const;

        template<class T>
        void AddBuiltinParameter(std::string name, std::vector<std::string> regex, ConverterFunction<T> converter,
            bool preferForRegexMatch = false, SourceLocation location = SourceLocation::current());

        template<class T>
        void AddParameter(ParameterType parameter, ConverterFunction<T> converter);

        std::map<std::string, const ParameterType, std::less<>> parameterTypesByName;
        std::map<std::string, std::vector<const ParameterType*>, std::less<>> parameterTypesByRegex;
    };

    /////////////////////
    // Implementations //
    /////////////////////

    template<class To>
    To StringTo(const std::string& str)
    {
        if (str.empty())
        {
            return {};
        }

        std::istringstream stream{ str };

        To convertTo{};
        stream >> convertTo;

        if (stream.fail())
        {
            throw ConversionError{ "Cannot convert parameter " + str + " in to " + typeid(To).name() };
        }

        return convertTo;
    }

    template<class T>
    ConverterTypeMap<T>::Proxy::Proxy(ConverterMap& map)
        : map{ &map }
    {}

    template<class T>
    ConverterEntry ConverterTypeMap<T>::Proxy::MakeEntry(ConverterFunction<T> func)
    {
        // The value type a converter produces, without std::optional. Converters
        // registered as ConverterFunction<std::optional<T>> and ConverterFunction<T>
        // both report T.
        using ConverterValueType = typename detail::ConverterValueType<std::remove_cv_t<T>>::Type;

        return ConverterEntry{
            [func = std::move(func)](const ConvertFunctionArg& args)
            {
                return std::any{ func(args) };
            },
            typeid(ConverterValueType),
            typeid(T),
        };
    }

    template<class T>
    void ConverterTypeMap<T>::Proxy::Emplace(const std::string& name, ConverterFunction<T> func)
    {
        (*map)[name] = MakeEntry(std::move(func));
    }

    template<class T>
    ConverterTypeMap<T>::Proxy::TypedAccessor::TypedAccessor(const AnyConverterFunction& func)
        : func{ &func }
    {}

    template<class T>
    T ConverterTypeMap<T>::Proxy::TypedAccessor::operator()(const ConvertFunctionArg& args) const
    {
        return std::any_cast<T>((*func)(args));
    }

    template<class T>
    auto ConverterTypeMap<T>::Proxy::At(const std::string& name) -> TypedAccessor
    {
        const auto& entry = map->at(name);
        if (entry.resultType != typeid(T))
        {
            throw ConverterTypeMismatch{ name, entry.resultType, typeid(T) };
        }
        return TypedAccessor{ entry.function };
    }

    template<class T>
    auto ConverterTypeMap<T>::Instance() -> Proxy
    {
        return Proxy{ ConverterRegistry::Instance() };
    }

    template<class T>
    void ParameterRegistry::AddParameter(std::string name, std::vector<std::string> regex, ConverterFunction<T> converter,
        SourceLocation location)
    {
        AddParameter(ParameterType{ std::move(name), std::move(regex), false, false, false, location }, converter);
    }

    template<class T>
    void ParameterRegistry::AddBuiltinParameter(std::string name, std::vector<std::string> regex, ConverterFunction<T> converter,
        bool preferForRegexMatch, SourceLocation location)
    {
        AddParameter(ParameterType{ std::move(name), std::move(regex), true, false, preferForRegexMatch, location }, converter);
    }

    template<class T>
    void ParameterRegistry::AddParameter(ParameterType parameter, ConverterFunction<T> converter)
    {
        AssertParameterIsUnique(parameter.name);

        AddParameter(parameter);

        ConverterTypeMap<T>::Instance().Emplace(parameter.name, converter);
    }
}

#endif
