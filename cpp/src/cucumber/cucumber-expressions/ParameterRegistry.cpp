#include "cucumber/cucumber-expressions/ParameterRegistry.hpp"
#include "cucumber/cucumber-expressions/Errors.hpp"
#include "cucumber/cucumber-expressions/SourceLocation.hpp"
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <map>
#include <optional>
#include <regex>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <typeindex>
#include <utility>
#include <vector>

namespace cucumber::cucumber_expressions
{
    namespace
    {
        bool CaseInsensitiveCharEquals(char lhs, char rhs)
        {
            return std::tolower(static_cast<unsigned char>(lhs)) == std::tolower(static_cast<unsigned char>(rhs));
        }

        bool CaseInsensitiveEquals(std::string_view lhs, std::string_view rhs)
        {
            return std::equal(lhs.begin(), lhs.end(), rhs.begin(), rhs.end(), CaseInsensitiveCharEquals);
        }

        template<class T>
        std::function<std::optional<T>(const ConvertFunctionArg&)> CreateStreamConverter()
        {
            return [](const ConvertFunctionArg& matches) -> std::optional<T>
            {
                if (!matches.empty() && matches.front().has_value())
                {
                    return StringTo<T>(*matches.front());
                }

                return std::nullopt;
            };
        };

        std::function<std::optional<std::string>(const ConvertFunctionArg&)> CreateStringConverter()
        {
            return [](const ConvertFunctionArg& matches) -> std::optional<std::string>
            {
                // The string regex only matches when exactly one of its quote groups did, so a value is always present.
                const auto quoted = std::find_if(matches.begin(), matches.end(),
                    [](const std::optional<std::string>& match)
                    {
                        return match.has_value();
                    });
                std::string str = **quoted;

                str = std::regex_replace(str, std::regex(R"__(\\")__"), "\"");
                str = std::regex_replace(str, std::regex(R"__(\\')__"), "'");

                return str;
            };
        }

        std::function<std::optional<std::int8_t>(const ConvertFunctionArg&)> CreateByteConverter()
        {
            return [](const ConvertFunctionArg& matches) -> std::optional<std::int8_t>
            {
                if (!matches.empty() && matches.front().has_value())
                {
                    return static_cast<std::int8_t>(StringTo<std::int32_t>(*matches.front()));
                }

                return std::nullopt;
            };
        }

        bool SortMappedByRegex(const ParameterType* lhs, const ParameterType* rhs)
        {
            if (lhs->preferForRegexMatch && !rhs->preferForRegexMatch)
            {
                return true;
            }

            if (!lhs->preferForRegexMatch && rhs->preferForRegexMatch)
            {
                return false;
            }

            return lhs->name < rhs->name;
        }

        std::string Join(const std::vector<std::string>& values, const std::string& separator)
        {
            std::string result;
            bool first = true;
            for (const auto& value : values)
            {
                if (!first)
                {
                    result += separator;
                }
                result += value;
                first = false;
            }
            return result;
        }
    }

    CustomParameterEntry::CustomParameterEntry(CustomParameterEntryParams params, std::size_t localId, SourceLocation location)
        : params{ std::move(params) }
        , localId{ localId }
        , location{ location }
    {}

    bool CustomParameterEntry::operator==(const CustomParameterEntry& other) const
    {
        return std::tie(params.name, params.regex) == std::tie(other.params.name, other.params.regex);
    }

    bool CustomParameterEntry::operator!=(const CustomParameterEntry& other) const
    {
        return !(*this == other);
    }

    bool CustomParameterEntry::operator<(const CustomParameterEntry& other) const
    {
        return std::tie(params.name, params.regex) < std::tie(other.params.name, other.params.regex);
    }

    bool CustomParameterEntry::operator<=(const CustomParameterEntry& other) const
    {
        return !(other < *this);
    }

    bool CustomParameterEntry::operator>(const CustomParameterEntry& other) const
    {
        return other < *this;
    }

    bool CustomParameterEntry::operator>=(const CustomParameterEntry& other) const
    {
        return !(*this < other);
    }

    template<>
    std::string StringTo<std::string>(const std::string& str)
    {
        return str;
    }

    template<>
    std::int32_t StringTo<std::int32_t>(const std::string& str)
    {
        return std::stoi(str);
    }

    template<>
    std::int64_t StringTo<std::int64_t>(const std::string& str)
    {
        return std::stoll(str);
    }

    template<>
    float StringTo<float>(const std::string& str)
    {
        return std::stof(str);
    }

    template<>
    double StringTo<double>(const std::string& str)
    {
        return std::stod(str);
    }

    template<>
    bool StringTo<bool>(const std::string& str)
    {
        return CaseInsensitiveEquals(str, "true") || CaseInsensitiveEquals(str, "1") || CaseInsensitiveEquals(str, "yes") ||
               CaseInsensitiveEquals(str, "on") || CaseInsensitiveEquals(str, "enabled") || CaseInsensitiveEquals(str, "active");
    }

    ConverterTypeMismatch::ConverterTypeMismatch(const std::string& name, std::type_index registered, std::type_index requested)
        : std::runtime_error{ "Converter for parameter type '" + name + "' produces '" + registered.name() + "' but '" + requested.name() +
                              "' was requested" }
        , registered{ registered }
        , requested{ requested }
    {}

    ConverterMap& ConverterRegistry::Instance()
    {
        return *ActivePtr();
    }

    ConverterMap& ConverterRegistry::LocalInstance()
    {
        static ConverterMap map;
        return map;
    }

    void ConverterRegistry::SetInstance(ConverterMap* external)
    {
        ActivePtr() = external != nullptr ? external : &LocalInstance();
    }

    void ConverterRegistry::TakeSnapshot()
    {
        Snapshot() = Instance();
    }

    void ConverterRegistry::RestoreSnapshot()
    {
        Instance() = Snapshot();
    }

    std::optional<std::type_index> ConverterRegistry::ValueType(std::string_view name)
    {
        const auto& map = Instance();
        if (const auto iter = map.find(name); iter != map.end() && iter->second.function)
        {
            return iter->second.valueType;
        }
        return std::nullopt;
    }

    ConverterMap*& ConverterRegistry::ActivePtr()
    {
        static ConverterMap* ptr = &LocalInstance();
        return ptr;
    }

    ConverterMap& ConverterRegistry::Snapshot()
    {
        static ConverterMap snapshot;
        return snapshot;
    }

    ParameterRegistry::ParameterRegistry(const std::set<CustomParameterEntry, std::less<>>& customParameters)
    {
        const static std::string integerNegativeRegex{ R"__(-?\d+)__" };
        const static std::string integerPositiveRegex{ R"__(\d+)__" };
        const static std::string floatRegex{ R"__([-+]?(?:\d+(?:\.\d+)?|\.\d+)(?:[Ee][+-]?\d+)?)__" };
        const static std::string stringRegex{ R"__("([^"\\]*(\\.[^"\\]*)*)"|'([^'\\]*(\\.[^'\\]*)*)')__" };
        const static std::string wordRegex{ R"__([^\s]+)__" };
        const static std::string anonymousRegex{ R"__(.*)__" };

        AddBuiltinParameter("int", { integerNegativeRegex, integerPositiveRegex }, CreateStreamConverter<std::int32_t>(), true);
        AddBuiltinParameter("float", { floatRegex }, CreateStreamConverter<float>());
        AddBuiltinParameter("word", { wordRegex }, CreateStreamConverter<std::string>());
        AddBuiltinParameter("string", { stringRegex }, CreateStringConverter());
        AddBuiltinParameter("", { anonymousRegex }, CreateStreamConverter<std::string>());
        AddBuiltinParameter("bigdecimal", { floatRegex }, CreateStreamConverter<double>());
        AddBuiltinParameter("biginteger", { { integerNegativeRegex, integerPositiveRegex } }, CreateStreamConverter<std::int64_t>());
        AddBuiltinParameter("byte", { { integerNegativeRegex, integerPositiveRegex } }, CreateByteConverter());
        AddBuiltinParameter("short", { { integerNegativeRegex, integerPositiveRegex } }, CreateStreamConverter<std::int16_t>());
        AddBuiltinParameter("long", { { integerNegativeRegex, integerPositiveRegex } }, CreateStreamConverter<std::int64_t>());
        AddBuiltinParameter("double", { floatRegex }, CreateStreamConverter<double>());

        // extension
        AddBuiltinParameter("bool", { wordRegex }, CreateStreamConverter<bool>());

        for (const auto& parameter : customParameters)
        {
            AddParameter(ParameterType{
                parameter.params.name,
                { std::string(parameter.params.regex) },
                false,
                parameter.params.useForSnippets,
                false,
                parameter.location,
            });
        }
    }

    const std::map<std::string, const ParameterType, std::less<>>& ParameterRegistry::GetParameters() const
    {
        return parameterTypesByName;
    }

    const ParameterType& ParameterRegistry::Lookup(const std::string& name) const
    {
        return parameterTypesByName.at(name);
    }

    const ParameterType* ParameterRegistry::LookupByRegexp(const std::string& regex) const
    {
        const auto iter = parameterTypesByRegex.find(regex);
        if (iter == parameterTypesByRegex.end())
        {
            return nullptr;
        }

        const auto& parameters = iter->second;

        if (parameters.empty())
        {
            return nullptr;
        }

        if (parameters.size() > 1 && !parameters.front()->preferForRegexMatch)
        {
            std::vector<std::string> parameterNames;
            parameterNames.reserve(parameters.size());
            for (const auto* parameter : parameters)
            {
                parameterNames.push_back(parameter->name);
            }

            throw CucumberExpressionError{ "There are multiple parameter types but none are prefered for the regexp \"" + regex +
                                           "\": " + Join(parameterNames, ", ") };
        }

        return parameters.front();
    }

    void ParameterRegistry::AddParameter(ParameterType parameter)
    {
        AssertParameterIsUnique(parameter.name);

        const auto& [iter, _temp] = parameterTypesByName.try_emplace(parameter.name, parameter);
        const auto& [key, value] = *iter;

        for (const auto& regex : parameter.regex)
        {
            auto& existingParametersByRegex = parameterTypesByRegex[regex];
            if (!existingParametersByRegex.empty() && existingParametersByRegex.front()->preferForRegexMatch &&
                parameter.preferForRegexMatch)
            {
                throw CucumberExpressionError{ "There can only be one preferential parameter type per regexp.\nThe regexp \"" + regex +
                                               "\" is used for two preferential parameter types, " +
                                               existingParametersByRegex.front()->name + " and " + parameter.name };
            }

            existingParametersByRegex.push_back(&value);
            std::sort(existingParametersByRegex.begin(), existingParametersByRegex.end(), SortMappedByRegex);
        }
    }

    void ParameterRegistry::AssertParameterIsUnique(const std::string& name) const
    {
        if (parameterTypesByName.find(name) != parameterTypesByName.end())
        {
            if (name.empty())
            {
                throw CucumberExpressionError{ "The anonymous parameter type has already been defined" };
            }

            throw CucumberExpressionError{ "There is already a parameter with name " + name };
        }
    }
}
