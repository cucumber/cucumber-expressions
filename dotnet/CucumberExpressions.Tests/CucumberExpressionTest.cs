using System;
using System.Collections.Generic;
using System.IO;
using System.Globalization;
using System.Linq;
using AwesomeAssertions;
using Xunit;
using Xunit.Abstractions;

namespace CucumberExpressions.Tests;

public class CucumberExpressionTest : CucumberExpressionTestBase
{
    private readonly IParameterTypeRegistry _parameterTypeRegistry = new StubParameterTypeRegistry();
    private readonly ITestOutputHelper _testOutputHelper;

    public CucumberExpressionTest(ITestOutputHelper testOutputHelper)
    {
        _testOutputHelper = testOutputHelper;
    }

    public static IEnumerable<object[]> acceptance_tests_pass_data()
        => GetTestDataFiles("cucumber-expression", "matching")
            //.Where(file => file.Contains("matches-single-quoted-string-with-escaped-single-quote"))
            .Select(file => new object[]
            {
                Path.GetFileNameWithoutExtension(file),
                ParseYaml<Expectation>(file)
            });


    [Theory, MemberData(nameof(acceptance_tests_pass_data))]
    [System.Diagnostics.CodeAnalysis.SuppressMessage("Usage", "xUnit1026:Theory methods should use all of their parameters", Justification = "<Pending>")]
    public void Acceptance_tests_pass(string testCase, Expectation expectation)
    {
        _testOutputHelper.WriteLine(testCase);
        _testOutputHelper.WriteLine(ToYaml(expectation));
        if (expectation.exception == null)
        {
            CucumberExpression expression = new CucumberExpression(expectation.expression, _parameterTypeRegistry);
            _testOutputHelper.WriteLine(expression.Regex.ToString());
            var match = MatchExpression(expression, expectation.text);

            var values = match?.Select(Canonical).ToList();

            Assert.Equal(expectation.expected_args?.Select(arg => Canonical(arg.value)).ToList(), values);
        }
        else
        {
            FluentActions.Invoking(() =>
                {
                    CucumberExpression expression = new CucumberExpression(expectation.expression, _parameterTypeRegistry);
                    MatchExpression(expression, expectation.text);
                })
                .Should().Throw<CucumberExpressionException>().WithMessage(expectation.exception);
        }
    }

    // expected_args arrive from YAML as strings. Round both sides through the
    // same numeric normalisation so 1500.0 and 1500 are not spuriously unequal.
    private static string Canonical(object value)
        => value switch
        {
            null => null,
            double d => d.ToString("R", CultureInfo.InvariantCulture),
            // Format the float directly; widening to double would expose
            // single-precision noise (3.141593f becomes 3.1415929794311523).
            float f => f.ToString("R", CultureInfo.InvariantCulture),
            int i => i.ToString(CultureInfo.InvariantCulture),
            string s when double.TryParse(s, NumberStyles.Float, CultureInfo.InvariantCulture, out var parsed)
                => parsed.ToString("R", CultureInfo.InvariantCulture),
            _ => value.ToString()
        };

    public class Expectation
    {
        public string expression;
        public string text;
        // ReSharper disable once InconsistentNaming
        public List<ExpectedArgument> expected_args;
        public string exception;
    }

    public class ExpectedArgument
    {
        public string value;
        public int? start;
        public int? end;
    }

    // Misc tests

    [Fact]
    void exposes_source()
    {
        var expr = "I have {int} cuke(s)";
        Assert.Equal(expr, new CucumberExpression(expr, _parameterTypeRegistry).Source);
    }
}
