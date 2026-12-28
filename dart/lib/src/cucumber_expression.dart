import 'package:cucumber_expressions/src/argument.dart';
import 'package:cucumber_expressions/src/ast.dart';
import 'package:cucumber_expressions/src/cucumber_expression_parser.dart';
import 'package:cucumber_expressions/src/errors.dart';
import 'package:cucumber_expressions/src/expression.dart';
import 'package:cucumber_expressions/src/group.dart';
import 'package:cucumber_expressions/src/group_builder.dart';
import 'package:cucumber_expressions/src/parameter_type.dart';
import 'package:cucumber_expressions/src/parameter_type_lookup.dart';
import 'package:cucumber_expressions/src/parameter_type_registry.dart';
import 'package:cucumber_expressions/src/tree_regexp.dart';

final RegExp _escapePattern = RegExp(r'([\\^\[({$.|?*+})\]])');

/// An [Expression] written in the Cucumber Expression syntax.
///
/// Create instances with `ExpressionFactory.createExpression`.
final class CucumberExpression implements Expression {
  CucumberExpression._(this._expression, this._parameterTypeRegistry) {
    final parser = CucumberExpressionParser();
    final ast = parser.parse(_expression);
    _matcher = RegExp(_rewriteToRegex(ast));
  }

  final String _expression;
  final ParameterTypeRegistry _parameterTypeRegistry;
  final List<ParameterType<Object?>> _parameterTypes = [];
  late final TreeRegexp _treeRegexp;
  late final RegExp _matcher;

  String _rewriteToRegex(Node node) {
    switch (node.type) {
      case NodeType.text:
        return _escapeRegex(node.text());
      case NodeType.optional:
        return _rewriteOptional(node);
      case NodeType.alternation:
        return _rewriteAlternation(node);
      case NodeType.alternative:
        return _rewriteAlternative(node);
      case NodeType.parameter:
        return _rewriteParameter(node);
      case NodeType.expression:
        return _rewriteExpression(node);
    }
  }

  static String _escapeRegex(String expression) {
    return expression.replaceAllMapped(
      _escapePattern,
      (m) => '\\${m.group(1)}',
    );
  }

  String _rewriteOptional(Node node) {
    _assertNoParameters(
      node,
      (astNode) => createParameterIsNotAllowedInOptional(astNode, _expression),
    );
    _assertNoOptionals(
      node,
      (astNode) => createOptionalIsNotAllowedInOptional(astNode, _expression),
    );
    _assertNotEmpty(
      node,
      (astNode) => createOptionalMayNotBeEmpty(astNode, _expression),
    );
    final regex = (node.nodes ?? []).map(_rewriteToRegex).join();
    return '(?:$regex)?';
  }

  String _rewriteAlternation(Node node) {
    for (final alternative in node.nodes ?? <Node>[]) {
      final altNodes = alternative.nodes;
      if (altNodes == null || altNodes.isEmpty) {
        throw createAlternativeMayNotBeEmpty(alternative, _expression);
      }
      _assertNotEmpty(
        alternative,
        (astNode) => createAlternativeMayNotExclusivelyContainOptionals(
          astNode,
          _expression,
        ),
      );
    }
    final regex = (node.nodes ?? []).map(_rewriteToRegex).join('|');
    return '(?:$regex)';
  }

  String _rewriteAlternative(Node node) {
    return (node.nodes ?? []).map(_rewriteToRegex).join();
  }

  String _rewriteParameter(Node node) {
    final name = node.text();
    final parameterType = lookupParameterTypeByName(
      _parameterTypeRegistry,
      name,
    );
    if (parameterType == null) {
      throw createUndefinedParameterType(node, _expression, name);
    }
    _parameterTypes.add(parameterType);
    final regexps = parameterType.regexpStrings;
    if (regexps.length == 1) {
      return '(${regexps[0]})';
    }
    return '((?:${regexps.join(')|(?:')}))';
  }

  String _rewriteExpression(Node node) {
    // Dart omits group offsets, so capture the text before each parameter.
    final pattern = StringBuffer('^');
    final matcher = StringBuffer('^');
    final prefix = StringBuffer();
    for (final child in node.nodes!) {
      final part = _rewriteToRegex(child);
      pattern.write(part);
      if (child.type == NodeType.parameter) {
        matcher.write('($prefix)$part');
        prefix.clear();
      } else {
        prefix.write(part);
      }
    }
    _treeRegexp = TreeRegexp.fromString('$pattern\$');
    final instrumented = '$matcher$prefix\$';
    if (!RegExp(r'\\[1-9]').hasMatch(instrumented)) return instrumented;
    return _adjustBackreferences(instrumented);
  }

  // Each prefix capture shifts the numbering of subsequent groups.
  String _adjustBackreferences(String pattern) {
    final indices = <int>[0];
    void visit(GroupBuilder group, int shift) {
      indices.add(indices.length + shift);
      for (final child in group.children) {
        visit(child, shift);
      }
    }

    final parameters = _treeRegexp.groupBuilder.children;
    for (var i = 0; i < parameters.length; i++) {
      visit(parameters[i], i + 1);
    }

    // Skip character classes and escaped backslashes.
    final tokens = RegExp(r'\[(?:\\.|[^\]\\])*\]|\\([1-9]\d*)|\\.');
    return pattern.replaceAllMapped(tokens, (match) {
      final digits = match[1];
      if (digits == null) return match[0]!;
      final index = int.tryParse(digits);
      if (index != null && index < indices.length) return '\\${indices[index]}';

      // Keep numeric escapes from becoming references to new captures.
      final octal = RegExp(
        '^[1-3][0-7]{0,2}|^[4-7][0-7]?',
      ).stringMatch(digits);
      if (octal == null) return digits;
      final hex = int.parse(octal, radix: 8).toRadixString(16).padLeft(2, '0');
      return '\\x$hex${digits.substring(octal.length)}';
    });
  }

  void _assertNotEmpty(
    Node node,
    CucumberExpressionException Function(Node astNode) createException,
  ) {
    final textNodes = (node.nodes ?? []).where(
      (astNode) => NodeType.text == astNode.type,
    );
    if (textNodes.isEmpty) {
      throw createException(node);
    }
  }

  void _assertNoParameters(
    Node node,
    CucumberExpressionException Function(Node astNode) createException,
  ) {
    final parameterNodes = (node.nodes ?? [])
        .where((astNode) => NodeType.parameter == astNode.type)
        .toList();
    if (parameterNodes.isNotEmpty) {
      throw createException(parameterNodes[0]);
    }
  }

  void _assertNoOptionals(
    Node node,
    CucumberExpressionException Function(Node astNode) createException,
  ) {
    final optionalNodes = (node.nodes ?? [])
        .where((astNode) => NodeType.optional == astNode.type)
        .toList();
    if (optionalNodes.isNotEmpty) {
      throw createException(optionalNodes[0]);
    }
  }

  @override
  List<Argument<Object?>>? match(String text) {
    final match = _matcher.firstMatch(text);
    if (match == null) {
      return null;
    }
    final parameters = <Group>[];
    var index = 1;
    var offset = match.start;
    for (final builder in _treeRegexp.groupBuilder.children) {
      offset += match.group(index++)!.length;
      final parameter = builder.build(match, () => index++, start: offset);
      parameters.add(parameter);
      offset = parameter.end!;
    }
    return buildArguments(
      buildGroup(match[0], match.start, match.end, parameters),
      _parameterTypes,
    );
  }

  @override
  RegExp get regexp => _treeRegexp.regexp;

  @override
  String get source => _expression;
}

/// Creates a [CucumberExpression] using [parameterTypeRegistry] to resolve
/// parameter types in [expression].
CucumberExpression createCucumberExpression(
  String expression,
  ParameterTypeRegistry parameterTypeRegistry,
) {
  return CucumberExpression._(expression, parameterTypeRegistry);
}
