import 'package:cucumber_expressions/src/ast.dart';
import 'package:test/test.dart';

void main() {
  test('provides syntax labels for diagnostics only on punctuation', () {
    for (final (token, symbol, purpose) in [
      (TokenType.beginOptional, '(', 'optional text'),
      (TokenType.endOptional, ')', 'optional text'),
      (TokenType.beginParameter, '{', 'a parameter'),
      (TokenType.endParameter, '}', 'a parameter'),
      (TokenType.alternation, '/', 'alternation'),
      (TokenType.text, '', ''),
      (TokenType.whiteSpace, '', ''),
      (TokenType.startOfLine, '', ''),
      (TokenType.endOfLine, '', ''),
    ]) {
      expect(symbolOf(token), symbol, reason: token.name);
      expect(purposeOf(token), purpose, reason: token.name);
    }
  });

  test('rejects a node with neither children nor a token', () {
    expect(
      () => Node(NodeType.text, null, null, 0, 0),
      throwsArgumentError,
    );
  });
}
