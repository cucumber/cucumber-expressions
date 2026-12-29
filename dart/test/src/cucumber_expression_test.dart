import 'package:cucumber_expressions/src/cucumber_expression.dart';
import 'package:cucumber_expressions/src/errors.dart';
import 'package:cucumber_expressions/src/parameter_type.dart';
import 'package:cucumber_expressions/src/parameter_type_registry.dart';
import 'package:test/test.dart';

List<Object?>? match(String expression, String text) =>
    createCucumberExpression(
      expression,
      ParameterTypeRegistry(),
    ).match(text)?.map((argument) => argument.getValue()).toList();

void main() {
  group('CucumberExpression', () {
    test('preserves backreferences in custom parameter types', () {
      final registry = ParameterTypeRegistry()
        ..defineParameterType(
          ParameterType<String>('pair', r'([a-z])\3', 'String', null),
        );
      final expression = createCucumberExpression('{int} {pair}', registry);
      expect(expression.match('1 xx')!.last.getValue(), 'x');
      expect(expression.match('1 xy'), isNull);
    });

    test('keeps numeric escapes distinct from backreferences', () {
      final registry = ParameterTypeRegistry()
        ..defineParameterType(
          ParameterType<String>('escaped', r'\2\8\\1', 'String', null),
        );
      final expression = createCucumberExpression('{escaped}', registry);
      expect(expression.match('\x028\\1')!.single.getValue(), '\x028\\1');
    });

    test('keeps numeric escapes separate from a preceding backreference', () {
      for (final digit in ['8', '9']) {
        final registry = ParameterTypeRegistry()
          ..defineParameterType(
            ParameterType<String>(
              'pair',
              r'([a-z])\2\' + digit,
              'String',
              null,
            ),
          );
        final expression = createCucumberExpression('{pair}', registry);
        expect(expression.match('xx$digit')?.single.getValue(), 'x');
        expect(expression.match('\x03$digit'), isNull);
      }
    });

    test('matches the complete text', () {
      expect(match('{int}', '42'), equals([42]));
      expect(match('{int}', '42 cucumbers'), isNull);
    });

    test('matches exponent floats and rejects grouped numbers', () {
      expect(match('{float}', '-.1E+2'), equals([-10.0]));
      expect(match('{float}', '1,000.1'), isNull);
    });

    test('rejects incomplete floats', () {
      for (final text in ['+', '-', '.', '1.', '1E', '1E+']) {
        expect(match('{float}', text), isNull);
      }
    });

    test('exposes its source', () {
      const source = 'I have {int} cuke(s)';
      expect(
        createCucumberExpression(source, ParameterTypeRegistry()).source,
        source,
      );
    });

    test('rejects an alternation inside a parameter name', () {
      expect(
        () => createCucumberExpression('{a/b}', ParameterTypeRegistry()),
        throwsA(
          isA<CucumberExpressionException>().having(
            (e) => e.toString(),
            'toString()',
            allOf(
              contains("Parameter names may not contain '{', '}', '(', ')', "),
              contains('{a/b}'),
            ),
          ),
        ),
      );
    });

    test('passes unmatched nested capture groups to transformers', () {
      final registry = ParameterTypeRegistry()
        ..defineParameterType(
          ParameterType<List<String?>>(
            'textOrNumber',
            RegExp('([A-Z]+)?(?: )?([0-9]+)?'),
            'List<String?>',
            (values) => values,
            useForSnippets: false,
            preferForRegexpMatch: true,
          ),
        );
      final expression = createCucumberExpression('{textOrNumber}', registry);

      expect(expression.match('TLA')!.single.getValue(), ['TLA', null]);
      expect(expression.match('123')!.single.getValue(), [null, '123']);
    });

    test('defers transformer failures until the argument is read', () {
      final registry = ParameterTypeRegistry()
        ..defineParameterType(
          ParameterType<String?>(
            'throwing',
            'bad',
            'String',
            (values) => throw StateError('Cannot transform ${values.first}'),
            useForSnippets: false,
            preferForRegexpMatch: true,
          ),
        );
      final arguments = createCucumberExpression(
        '{throwing}',
        registry,
      ).match('bad')!;

      expect(() => arguments.single.getValue(), throwsStateError);
    });
  });
}
