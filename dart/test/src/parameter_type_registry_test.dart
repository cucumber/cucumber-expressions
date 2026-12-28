import 'package:cucumber_expressions/src/errors.dart';
import 'package:cucumber_expressions/src/parameter_type.dart';
import 'package:cucumber_expressions/src/parameter_type_lookup.dart';
import 'package:cucumber_expressions/src/parameter_type_registry.dart';
import 'package:test/test.dart';

class Name {}

class Person {}

class Place {}

final RegExp capitalisedWord = RegExp(r'[A-Z]+\w+');

void main() {
  group('ParameterTypeRegistry', () {
    late ParameterTypeRegistry registry;

    setUp(() {
      registry = ParameterTypeRegistry();
    });

    test(
      'does not allow more than one preferential parameter type per regexp',
      () {
        registry
          ..defineParameterType(
            ParameterType<Name>(
              'name',
              capitalisedWord,
              'Name',
              (_) => Name(),
              useForSnippets: true,
              preferForRegexpMatch: true,
            ),
          )
          ..defineParameterType(
            ParameterType<Person>(
              'person',
              capitalisedWord,
              'Person',
              (_) => Person(),
              useForSnippets: true,
              preferForRegexpMatch: false,
            ),
          );
        expect(
          () => registry.defineParameterType(
            ParameterType<Place>(
              'place',
              capitalisedWord,
              'Place',
              (_) => Place(),
              useForSnippets: true,
              preferForRegexpMatch: true,
            ),
          ),
          throwsA(
            isA<CucumberExpressionException>().having(
              (e) => e.message,
              'message',
              equals(
                'There can only be one preferential parameter type per regexp. '
                'The regexp /${capitalisedWord.pattern}/ is used for two '
                'preferential parameter types, {name} and {place}',
              ),
            ),
          ),
        );
      },
    );

    test('looks up preferential parameter type by regexp', () {
      final name = ParameterType<Name>(
        'name',
        RegExp(r'[A-Z]+\w+'),
        'Name',
        (_) => Name(),
        useForSnippets: true,
        preferForRegexpMatch: false,
      );
      final person = ParameterType<Person>(
        'person',
        RegExp(r'[A-Z]+\w+'),
        'Person',
        (_) => Person(),
        useForSnippets: true,
        preferForRegexpMatch: true,
      );
      final place = ParameterType<Place>(
        'place',
        RegExp(r'[A-Z]+\w+'),
        'Place',
        (_) => Place(),
        useForSnippets: true,
        preferForRegexpMatch: false,
      );

      registry
        ..defineParameterType(name)
        ..defineParameterType(person)
        ..defineParameterType(place);

      expect(
        lookupParameterTypeByRegexp(
          registry,
          r'[A-Z]+\w+',
          RegExp(r'([A-Z]+\w+) and ([A-Z]+\w+)'),
          'Lisa and Bob',
        ),
        same(person),
      );
    });

    test('rejects duplicate names and preserves non-preferential types', () {
      registry.defineParameterType(
        ParameterType<Name>(
          'name',
          'name',
          'Name',
          (_) => Name(),
        ),
      );
      expect(
        () => registry.defineParameterType(
          ParameterType<Person>(
            'name',
            'person',
            'Person',
            (_) => Person(),
          ),
        ),
        throwsA(isA<CucumberExpressionException>()),
      );

      registry
        ..defineParameterType(
          ParameterType<Person>(
            'person',
            'identity',
            'Person',
            (_) => Person(),
          ),
        )
        ..defineParameterType(
          ParameterType<Place>(
            'place',
            'identity',
            'Place',
            (_) => Place(),
          ),
        );
      expect(
        registeredParameterTypesByRegexp(
          registry,
          'identity',
        )!.map((type) => type.name),
        ['person', 'place'],
      );
    });

    test('does not allow the anonymous parameter type to be redefined', () {
      expect(
        () => registry.defineParameterType(
          ParameterType<String?>('', '.*', 'String', (values) => values.first),
        ),
        throwsA(
          isA<CucumberExpressionException>().having(
            (e) => e.message,
            'message',
            equals('The anonymous parameter type has already been defined'),
          ),
        ),
      );
    });

    test('contains the complete built-in registry contract', () {
      expect(
        registeredParameterTypes(registry).map((type) => type.name),
        containsAll([
          'int',
          'float',
          'word',
          'string',
          '',
          'double',
          'bigdecimal',
          'byte',
          'short',
          'long',
          'biginteger',
        ]),
      );
      expect(
        registeredParameterTypeByName(registry, '')!.useForSnippets,
        isFalse,
      );
      expect(
        registeredParameterTypeByName(registry, 'int')!.preferForRegexpMatch,
        isTrue,
      );
    });
  });
}
