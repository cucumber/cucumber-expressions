import 'package:cucumber_expressions/src/ast.dart';
import 'package:test/test.dart';

void main() {
  test('rejects a node with neither children nor a token', () {
    expect(
      () => Node(NodeType.text, null, null, 0, 0),
      throwsArgumentError,
    );
  });
}
