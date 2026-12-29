#include "cucumber/cucumber-expressions/Expression.hpp"
#include "cucumber/cucumber-expressions/ParameterRegistry.hpp"
#include "gmock/gmock.h"
#include <cstdint>
#include <gtest/gtest.h>
#include <optional>
#include <string>
#include <typeindex>

namespace cucumber::cucumber_expressions
{
    namespace
    {
        struct Colour
        {
            std::string name;
        };

        struct ScopedConverterMap
        {
            ScopedConverterMap()
            {
                ConverterRegistry::SetInstance(&converters);
            }

            ~ScopedConverterMap()
            {
                ConverterRegistry::SetInstance(previous);
            }

            ScopedConverterMap(const ScopedConverterMap&) = delete;
            ScopedConverterMap& operator=(const ScopedConverterMap&) = delete;
            ScopedConverterMap(ScopedConverterMap&&) = delete;
            ScopedConverterMap& operator=(ScopedConverterMap&&) = delete;

            ConverterMap* previous{ &ConverterRegistry::Instance() };
            ConverterMap converters;
        };

        struct TestConverterRegistry : testing::Test
        {
            ScopedConverterMap scope;
            ConverterMap& converters{ scope.converters };
            ParameterRegistry parameterRegistry{ {} };
        };
    }

    TEST_F(TestConverterRegistry, ReportsBuiltinValueTypes)
    {
        EXPECT_THAT(ConverterRegistry::ValueType("int"), testing::Optional(std::type_index{ typeid(std::int32_t) }));
        EXPECT_THAT(ConverterRegistry::ValueType("float"), testing::Optional(std::type_index{ typeid(float) }));
        EXPECT_THAT(ConverterRegistry::ValueType("word"), testing::Optional(std::type_index{ typeid(std::string) }));
        EXPECT_THAT(ConverterRegistry::ValueType("string"), testing::Optional(std::type_index{ typeid(std::string) }));
        EXPECT_THAT(ConverterRegistry::ValueType(""), testing::Optional(std::type_index{ typeid(std::string) }));
        EXPECT_THAT(ConverterRegistry::ValueType("bigdecimal"), testing::Optional(std::type_index{ typeid(double) }));
        EXPECT_THAT(ConverterRegistry::ValueType("biginteger"), testing::Optional(std::type_index{ typeid(std::int64_t) }));
        EXPECT_THAT(ConverterRegistry::ValueType("byte"), testing::Optional(std::type_index{ typeid(std::int8_t) }));
        EXPECT_THAT(ConverterRegistry::ValueType("short"), testing::Optional(std::type_index{ typeid(std::int16_t) }));
        EXPECT_THAT(ConverterRegistry::ValueType("long"), testing::Optional(std::type_index{ typeid(std::int64_t) }));
        EXPECT_THAT(ConverterRegistry::ValueType("double"), testing::Optional(std::type_index{ typeid(double) }));
        EXPECT_THAT(ConverterRegistry::ValueType("bool"), testing::Optional(std::type_index{ typeid(bool) }));
    }

    TEST_F(TestConverterRegistry, ReportsOptionalUnwrappedTypeOfCustomParameter)
    {
        parameterRegistry.AddParameter<std::optional<Colour>>("colour", { "red|blue" },
            [](const ConvertFunctionArg& args)
            {
                return std::make_optional(Colour{ args.at(0).value() });
            });

        EXPECT_THAT(ConverterRegistry::ValueType("colour"), testing::Optional(std::type_index{ typeid(Colour) }));
    }

    TEST_F(TestConverterRegistry, EmplaceReplacesConverterAndItsType)
    {
        ConverterTypeMap<std::optional<std::int32_t>>::Instance().Emplace("replaced",
            [](const ConvertFunctionArg&)
            {
                return std::make_optional(std::int32_t{ 1 });
            });
        ConverterTypeMap<std::optional<Colour>>::Instance().Emplace("replaced",
            [](const ConvertFunctionArg&)
            {
                return std::make_optional(Colour{ "red" });
            });

        EXPECT_THAT(ConverterRegistry::ValueType("replaced"), testing::Optional(std::type_index{ typeid(Colour) }));
    }

    TEST_F(TestConverterRegistry, ReportsNoTypeForUnknownOrEmptyConverter)
    {
        EXPECT_THAT(ConverterRegistry::ValueType("unknown"), testing::Eq(std::nullopt));

        converters.emplace("empty", ConverterEntry{});
        EXPECT_THAT(ConverterRegistry::ValueType("empty"), testing::Eq(std::nullopt));
    }

    TEST_F(TestConverterRegistry, SnapshotPreservesValueType)
    {
        parameterRegistry.AddParameter<std::optional<Colour>>("colour", { "red|blue" },
            [](const ConvertFunctionArg& args)
            {
                return std::make_optional(Colour{ args.at(0).value() });
            });
        ConverterRegistry::TakeSnapshot();
        converters.erase("colour");

        ConverterRegistry::RestoreSnapshot();

        EXPECT_THAT(ConverterRegistry::ValueType("colour"), testing::Optional(std::type_index{ typeid(Colour) }));
    }

    TEST_F(TestConverterRegistry, RequestingWrongTypeThrowsTypeMismatchInsteadOfBadAnyCast)
    {
        Expression expression{ "{int}", parameterRegistry };
        const auto arguments = expression.MatchToArguments("42");
        ASSERT_TRUE(arguments.has_value());

        EXPECT_THAT(arguments->at(0).GetValue<std::int32_t>(), testing::Eq(42));
        EXPECT_THROW(arguments->at(0).GetValue<std::int64_t>(), ConverterTypeMismatch);
        EXPECT_THROW(arguments->at(0).GetValue<std::optional<std::string>>(), ConverterTypeMismatch);
    }

    TEST_F(TestConverterRegistry, TypeMismatchReportsRegisteredAndRequestedTypes)
    {
        try
        {
            ConverterTypeMap<std::optional<std::int64_t>>::Instance().At("int");
            FAIL() << "Expected ConverterTypeMismatch";
        }
        catch (const ConverterTypeMismatch& error)
        {
            EXPECT_THAT(error.registered, testing::Eq(std::type_index{ typeid(std::optional<std::int32_t>) }));
            EXPECT_THAT(error.requested, testing::Eq(std::type_index{ typeid(std::optional<std::int64_t>) }));
            EXPECT_THAT(error.what(), testing::HasSubstr("'int'"));
        }
    }
}
