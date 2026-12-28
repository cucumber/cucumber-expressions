import 'package:cucumber_expressions/src/ast.dart';
import 'package:cucumber_expressions/src/cucumber_expression_tokenizer.dart';
import 'package:cucumber_expressions/src/errors.dart';

class _Result {
  const _Result(this.consumed, this.ast);

  final int consumed;
  final List<Node> ast;
}

typedef _Parser =
    _Result Function(String expression, List<Token> tokens, int current);

_Result _textNode(Token token) => _Result(1, [
  Node(NodeType.text, null, token.text, token.start, token.end),
]);

_Result _parseContent(String expression, List<Token> tokens, int current) {
  final token = tokens[current];
  return switch (token.type) {
    TokenType.beginOptional => _parseOptional(expression, tokens, current),
    TokenType.beginParameter => _parseParameter(expression, tokens, current),
    TokenType.alternation => throw createAlternationNotAllowedInOptional(
      expression,
      token,
    ),
    TokenType.startOfLine ||
    TokenType.endOfLine ||
    TokenType.whiteSpace ||
    TokenType.text ||
    TokenType.endOptional ||
    TokenType.endParameter => _textNode(token),
  };
}

_Result _parseName(String expression, List<Token> tokens, int current) {
  final token = tokens[current];
  return switch (token.type) {
    TokenType.whiteSpace || TokenType.text => _textNode(token),
    TokenType.startOfLine ||
    TokenType.endOfLine ||
    TokenType.beginOptional ||
    TokenType.endOptional ||
    TokenType.beginParameter ||
    TokenType.endParameter ||
    TokenType.alternation => throw createInvalidParameterTypeNameInNode(
      token,
      expression,
    ),
  };
}

final _Parser _parseParameter = _parseBetween(
  NodeType.parameter,
  TokenType.beginParameter,
  TokenType.endParameter,
  _parseName,
);

final _Parser _parseOptional = _parseBetween(
  NodeType.optional,
  TokenType.beginOptional,
  TokenType.endOptional,
  _parseContent,
);

_Result _parseAlternativeToken(
  String expression,
  List<Token> tokens,
  int current,
) {
  final token = tokens[current];
  if (token.type != TokenType.alternation) {
    return _parseContent(expression, tokens, current);
  }
  return _Result(1, [
    Node(NodeType.alternative, null, token.text, token.start, token.end),
  ]);
}

_Result _parseExpressionToken(
  String expression,
  List<Token> tokens,
  int current,
) {
  final previous = tokens[current - 1].type;
  if (previous != TokenType.startOfLine &&
      previous != TokenType.whiteSpace &&
      previous != TokenType.endParameter) {
    return _parseContent(expression, tokens, current);
  }

  final result = _parseTokensUntil(
    expression,
    _parseAlternativeToken,
    tokens,
    current,
    [TokenType.whiteSpace, TokenType.beginParameter],
  );
  final subCurrent = current + result.consumed;
  if (!result.ast.any((astNode) => astNode.type == NodeType.alternative)) {
    return _parseContent(expression, tokens, current);
  }

  final start = tokens[current].start;
  final end = tokens[subCurrent].start;
  return _Result(result.consumed, [
    Node(
      NodeType.alternation,
      _splitAlternatives(start, end, result.ast),
      null,
      start,
      end,
    ),
  ]);
}

final _Parser _parseCucumberExpression = _parseBetween(
  NodeType.expression,
  TokenType.startOfLine,
  TokenType.endOfLine,
  _parseExpressionToken,
);

/// Parses Cucumber Expression strings into syntax trees.
class CucumberExpressionParser {
  /// Creates a Cucumber Expression parser.
  CucumberExpressionParser();

  /// Parses [expression] and returns the root [Node].
  Node parse(String expression) {
    final tokenizer = CucumberExpressionTokenizer();
    final tokens = tokenizer.tokenize(expression);
    final result = _parseCucumberExpression(expression, tokens, 0);
    return result.ast[0];
  }
}

_Parser _parseBetween(
  NodeType type,
  TokenType beginToken,
  TokenType endToken,
  _Parser parseToken,
) {
  return (expression, tokens, current) {
    var subCurrent = current + 1;
    final result = _parseTokensUntil(
      expression,
      parseToken,
      tokens,
      subCurrent,
      [endToken],
    );
    subCurrent += result.consumed;

    if (tokens[subCurrent].type != endToken) {
      throw createMissingEndToken(
        expression,
        beginToken,
        endToken,
        tokens[current],
      );
    }
    final start = tokens[current].start;
    final end = tokens[subCurrent].end;
    final consumed = subCurrent + 1 - current;
    final ast = [Node(type, result.ast, null, start, end)];
    return _Result(consumed, ast);
  };
}

_Result _parseTokensUntil(
  String expression,
  _Parser parseToken,
  List<Token> tokens,
  int startAt,
  List<TokenType> endTokens,
) {
  var current = startAt;
  final ast = <Node>[];
  while (tokens[current].type != TokenType.endOfLine &&
      !endTokens.contains(tokens[current].type)) {
    final result = parseToken(expression, tokens, current);
    current += result.consumed;
    ast.addAll(result.ast);
  }
  return _Result(current - startAt, ast);
}

List<Node> _splitAlternatives(int start, int end, List<Node> alternation) {
  final separators = <Node>[];
  final alternatives = <List<Node>>[];
  var alternative = <Node>[];
  for (final n in alternation) {
    if (NodeType.alternative == n.type) {
      separators.add(n);
      alternatives.add(alternative);
      alternative = <Node>[];
    } else {
      alternative.add(n);
    }
  }
  alternatives.add(alternative);
  return _createAlternativeNodes(start, end, separators, alternatives);
}

List<Node> _createAlternativeNodes(
  int start,
  int end,
  List<Node> separators,
  List<List<Node>> alternatives,
) {
  final nodes = <Node>[];

  for (var i = 0; i < alternatives.length; i++) {
    final n = alternatives[i];
    if (i == 0) {
      final rightSeparator = separators[i];
      nodes.add(
        Node(NodeType.alternative, n, null, start, rightSeparator.start),
      );
    } else if (i == alternatives.length - 1) {
      final leftSeparator = separators[i - 1];
      nodes.add(Node(NodeType.alternative, n, null, leftSeparator.end, end));
    } else {
      final leftSeparator = separators[i - 1];
      final rightSeparator = separators[i];
      nodes.add(
        Node(
          NodeType.alternative,
          n,
          null,
          leftSeparator.end,
          rightSeparator.start,
        ),
      );
    }
  }
  return nodes;
}
