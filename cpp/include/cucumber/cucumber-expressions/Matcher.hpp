#ifndef CUCUMBER_EXPRESSION_MATCHER_HPP
#define CUCUMBER_EXPRESSION_MATCHER_HPP

#include "cucumber/cucumber-expressions/Argument.hpp"
#include "cucumber/cucumber-expressions/Expression.hpp"
#include "cucumber/cucumber-expressions/RegularExpression.hpp"
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace cucumber::cucumber_expressions
{
    using Matcher = std::variant<Expression, RegularExpression>;

    struct SourceVisitor
    {
        template<class T>
        std::string_view operator()(const T& expression) const
        {
            return expression.Source();
        }
    };

    struct PatternVisitor
    {
        template<class T>
        std::string_view operator()(const T& expression) const
        {
            return expression.Pattern();
        }
    };

    struct MatchVisitor
    {
        template<class T>
        std::optional<std::vector<Argument>> operator()(const T& expression) const
        {
            return expression.MatchToArguments(text);
        }

        const std::string& text;
    };
}

#endif
