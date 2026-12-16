#ifndef CUCUMBER_EXPRESSION_ARGUMENT_HPP
#define CUCUMBER_EXPRESSION_ARGUMENT_HPP

#include "cucumber/cucumber-expressions/Group.hpp"
#include "cucumber/cucumber-expressions/ParameterRegistry.hpp"
#include <optional>
#include <string>
#include <vector>

namespace cucumber::cucumber_expressions
{
    namespace detail
    {
        template<class T>
        struct AsOptional
        {
            using Type = std::optional<T>;
        };

        template<class T>
        struct AsOptional<std::optional<T>>
        {
            using Type = std::optional<T>;
        };

        template<class T>
        const T& TransformArgHelper(const T& val)
        {
            return val;
        }

        template<class T>
        const T& TransformArgHelper(const std::optional<T>& val)
        {
            return val.value();
        }
    }

    template<class T>
    T TransformArg(const std::string& name, const ConvertFunctionArg& match)
    {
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
            return TransformArg<T>(Name(), group.Values());
        }

        [[nodiscard]] ArgumentGroup Group() const;
        [[nodiscard]] std::string Name() const;

    private:
        ArgumentGroup group;
        const ParameterType* parameter;
    };
}

#endif
