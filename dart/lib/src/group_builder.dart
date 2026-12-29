import 'package:cucumber_expressions/src/group.dart';

class GroupBuilder {
  String source = '';

  bool capturing = true;
  final List<GroupBuilder> _groupBuilders = <GroupBuilder>[];

  void add(GroupBuilder groupBuilder) {
    _groupBuilders.add(groupBuilder);
  }

  Group build(RegExpMatch match, int Function() nextGroupIndex, {int? start}) {
    final groupIndex = nextGroupIndex();
    final value = match.group(groupIndex);
    final children = _groupBuilders
        .map((gb) => gb.build(match, nextGroupIndex))
        .toList();
    final offset = groupIndex == 0 ? match.start : start;
    return buildGroup(
      value,
      offset,
      offset == null ? null : offset + value!.length,
      children.isEmpty ? null : children,
    );
  }

  void setNonCapturing() {
    capturing = false;
  }

  List<GroupBuilder> get children => _groupBuilders;

  void moveChildrenTo(GroupBuilder groupBuilder) {
    _groupBuilders.forEach(groupBuilder.add);
  }
}
