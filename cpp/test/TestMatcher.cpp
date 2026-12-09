#include "cucumber/cucumber-expressions/Expression.hpp"
#include "cucumber/cucumber-expressions/Matcher.hpp"
#include "cucumber/cucumber-expressions/ParameterRegistry.hpp"
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <string>
#include <utility>
#include <variant>

namespace cucumber::cucumber_expressions
{
    TEST(TestMatcher, VisitorsDispatchToTheActiveExpression)
    {
        ParameterRegistry parameterRegistry{ {} };
        const Matcher matcher{ std::in_place_type<Expression>, "I have {int} cukes", parameterRegistry };
        const std::string text{ "I have 42 cukes" };

        EXPECT_THAT(std::visit(SourceVisitor{}, matcher), testing::Eq("I have {int} cukes"));
        EXPECT_THAT(std::visit(PatternVisitor{}, matcher), testing::Not(testing::IsEmpty()));
        EXPECT_THAT(std::visit(MatchVisitor{ text }, matcher).has_value(), testing::IsTrue());
    }
}
