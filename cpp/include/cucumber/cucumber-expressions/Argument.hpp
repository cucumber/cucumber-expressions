#ifndef CUCUMBER_EXPRESSION_ARGUMENT_HPP
#define CUCUMBER_EXPRESSION_ARGUMENT_HPP

#include "cucumber/cucumber-expressions/Group.hpp"
#include "cucumber/cucumber-expressions/ParameterRegistry.hpp"
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace cucumber::cucumber_expressions
{
    namespace detail
    {
        template<class T>
        struct IsOptional : std::false_type
        {};

        template<class T>
        struct IsOptional<std::optional<T>> : std::true_type
        {};

        template<class T>
        struct AsOptional
        {
            using Type = std::optional<std::remove_cv_t<T>>;
        };

        template<class T>
        struct AsOptional<std::optional<T>>
        {
            using Type = std::optional<std::remove_cv_t<T>>;
        };

        template<class T, class U>
        T TransformArgHelper(std::optional<U>&& val)
        {
            if constexpr (IsOptional<std::remove_cv_t<T>>::value)
            {
                return std::move(val);
            }
            else
            {
                return std::move(val).value();
            }
        }
    }

    template<class T>
    T TransformArg(const std::string& name, const ConvertFunctionArg& match)
    {
        static_assert(!std::is_reference_v<T>, "GetValue<T> returns by value; reference types are not supported");
        using ConverterResult = typename detail::AsOptional<T>::Type;
        return detail::TransformArgHelper<T>(ConverterTypeMap<ConverterResult>::Instance().At(name)(match));
    }

    struct Argument
    {
    private:
        Argument(ArgumentGroup group, const ParameterType& parameter);

    public:
        static std::vector<Argument> BuildArguments(const ArgumentGroup& group, const std::vector<ParameterType>& parameters);

        template<class T>
        T GetValue() const
        {
            return TransformArg<std::remove_cv_t<T>>(Name(), group.Values());
        }

        [[nodiscard]] ArgumentGroup Group() const;
        [[nodiscard]] std::string Name() const;

    private:
        ArgumentGroup group;
        const ParameterType* parameter;
    };
}

#endif
