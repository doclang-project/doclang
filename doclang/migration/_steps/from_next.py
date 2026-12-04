"""Steps from the development head to the newest released spec version (internal).

Every addition to the head schema that the previous version cannot express adds its rule here.
At release, ``utils/prepare_release.py`` renames this module to ``v<new>_to_<previous>.py`` and
creates a fresh, empty one. Do not mention version numbers in the messages for that reason.
"""

from __future__ import annotations

from itertools import pairwise

from lxml import etree

from doclang.migration._tree import Changes, is_element, local_name, remove_keeping_tail

_WHITESPACE = " \t\r\n"
_UNITS = {"hours": 3_600_000, "minutes": 60_000, "seconds": 1000, "msecs": 1}
# The source's terms, as of this step (kept here, so that the step does not change with later versions):
_SEMANTIC = frozenset(
    "text heading code formula page_header page_footer footnote list group field_region field_heading field_item key "
    "value picture table index track".split()
)
_HEAD = frozenset("label thread xref href layer location caption description summary custom".split())
_TEXT_LEVEL = frozenset(
    "content bold italic strikethrough underline superscript subscript rtl handwriting marker hint checkbox".split()
)
_SOURCED = frozenset(("formula", "code"))  # inline in a text, replaced by their source in the target


def migrate(root: etree._Element, changes: Changes) -> None:
    _time_tracks(root, changes)
    _reduce_transcripts(root, changes)


def _reduce_transcripts(root: etree._Element, changes: Changes) -> None:
    """A track's transcript can hold semantic elements now, as a list item, and its text can have an element head
    (a virtual <text>); in the target, it holds text-level content only. A <formula> or <code> inline in a turn's
    text is replaced by its source. A <text> or <group> without an element head and with text-level content only (a
    text: also inline formulas and code, replaced the same way; a group: also such texts and groups) is unwrapped into
    the transcript's text; other semantic elements, and element heads, are dropped."""
    unwrapped: list[etree._Element] = []
    sourced: list[etree._Element] = []
    dropped: list[etree._Element] = []
    heads: list[etree._Element] = []
    for track in [e for e in root.iter() if is_element(e) and local_name(e) == "track"]:
        in_cue_blocks = False
        for element in [c for c in track if is_element(c)]:
            name = local_name(element)
            in_cue_blocks = in_cue_blocks or name == "bdiv"
            if in_cue_blocks and name in _HEAD:
                changes.record("dropped", element, f"<{name}> in a transcript has no equivalent in the target version")
                heads.append(element)
                continue
            if name not in _SEMANTIC:
                continue
            if name in _SOURCED and _in_turn_text(element):
                _record_sourced(element, changes)
                sourced.append(element)
            elif _flattens(element):
                changes.record("mapped", element, f"<{name}> in a transcript unwrapped into the transcript's text")
                for inline in element.iter():
                    if inline is not element and is_element(inline) and local_name(inline) in _SOURCED:
                        _record_sourced(inline, changes)
                unwrapped.append(element)
            else:
                changes.record("dropped", element, f"<{name}> in a transcript has no equivalent in the target version")
                dropped.append(element)
    for element in heads:  # recorded first, in document order: changing the tree shifts the positions
        remove_keeping_tail(element)
    for element in dropped:
        _remove_apart(element)
    for element in sourced:
        _replace_by_source(element)
    for element in unwrapped:
        _flatten(element)


def _remove_apart(element: etree._Element) -> None:
    """Remove ``element`` but keep its text, keeping the words around it apart: it was a block of its own."""
    previous = element.getprevious()
    before = (previous.tail if previous is not None else element.getparent().text) or ""
    tail = element.tail or ""
    if tail and not tail[:1].isspace() and ((before and not before[-1:].isspace()) or _inline(previous)):
        element.tail = " " + tail
    remove_keeping_tail(element)


def _record_sourced(element: etree._Element, changes: Changes) -> None:
    name = local_name(element)
    changes.record("mapped", element, f"<{name}> in a transcript's text replaced by its source")


def _in_turn_text(element: etree._Element) -> bool:
    """Whether ``element``, a child of a track, is inline in the text of its turn: the turn has raw text, so it is a
    virtual <text>, and the element is part of it."""
    track = element.getparent()
    assert track is not None
    siblings = list(track)
    position = siblings.index(element)
    start = position
    while start > 0 and not _starts_turn(siblings[start]):
        start -= 1
    if not _starts_turn(siblings[start]):
        return False  # before the first cue block: not in a transcript
    end = position
    while end + 1 < len(siblings) and not _starts_turn(siblings[end + 1]):
        end += 1
    texts = [siblings[i].tail for i in range(start, end + 1)]
    return any((text or "").strip(_WHITESPACE) for text in texts)


def _starts_turn(element: etree._Element) -> bool:
    return is_element(element) and local_name(element) in ("bdiv", "voice")


def _source(element: etree._Element) -> str:
    """The source of a <formula> or <code>: its text, without its element head."""
    parts = [element.text or ""]
    for child in element:
        if not (is_element(child) and local_name(child) in _HEAD):
            parts.extend(child.itertext() if is_element(child) else [])
        parts.append(child.tail or "")
    return " ".join("".join(parts).split())


def _replace_by_source(element: etree._Element) -> None:
    """Replace ``element`` by its source, as text."""
    parent = element.getparent()
    assert parent is not None
    previous = element.getprevious()
    text = _source(element) + (element.tail or "")
    if previous is not None:
        previous.tail = (previous.tail or "") + text or None
    else:
        parent.text = (parent.text or "") + text or None
    parent.remove(element)


def _flattens(element: etree._Element) -> bool:
    """Whether ``element`` is a <text> or <group> without an element head that holds text-level content only (a
    group: also such texts and groups)."""
    name = local_name(element)
    if name not in ("text", "group"):
        return False
    for child in element:
        if not is_element(child):
            continue
        child_name = local_name(child)
        if child_name in _HEAD:
            return False
        if child_name in _TEXT_LEVEL or (name == "text" and child_name in _SOURCED):
            continue
        if name == "group" and _flattens(child):
            continue
        return False
    return True


def _inline(element: etree._Element | None) -> bool:
    return element is not None and is_element(element) and local_name(element) in _TEXT_LEVEL | _SOURCED


def _flatten(element: etree._Element) -> None:
    """Replace ``element`` by its content, recursively for the texts and groups in a group, keeping words apart."""
    for child in [c for c in element if is_element(c) and local_name(c) in ("text", "group")]:
        _flatten(child)
    for child in [c for c in element if is_element(c) and local_name(c) in _SOURCED]:
        _replace_by_source(child)
    parent = element.getparent()
    assert parent is not None
    previous = element.getprevious()
    children = list(element)
    text = (element.text or "").lstrip(_WHITESPACE)
    if children:
        children[-1].tail = (children[-1].tail or "").rstrip(_WHITESPACE) or None
    else:
        text = text.rstrip(_WHITESPACE)
    if not text and not children:
        remove_keeping_tail(element)
        return
    before = (previous.tail if previous is not None else parent.text) or ""
    if (before or _inline(previous)) and not before[-1:].isspace():
        before += " "  # the element was a block of its own: keep it apart from what precedes it
    tail = element.tail or ""
    if (tail or _inline(element.getnext())) and not tail[:1].isspace():
        tail = " " + tail  # ... and from what follows it
    if previous is not None:
        previous.tail = before + text or None
    else:
        parent.text = before + text or None
    if children:
        children[-1].tail = (children[-1].tail or "") + tail or None
    elif previous is not None:
        previous.tail = (previous.tail or "") + tail or None
    else:
        parent.text = (parent.text or "") + tail or None
    position = parent.index(element)
    parent.remove(element)
    for offset, child in enumerate(children):
        parent.insert(position + offset, child)


def _time_tracks(root: etree._Element, changes: Changes) -> None:
    """A cue block may have no start time now, and cue blocks and chapters may come in any order of time; in the
    target, every cue block has a start time, cue blocks come in non-decreasing order of start time, and chapters
    in strictly increasing order. Cue blocks without a start time are dropped; a track that is still out of order,
    or that has no cue blocks left, is dropped."""
    for track in [e for e in root.iter() if is_element(e) and local_name(e) == "track"]:
        blocks = _cue_blocks(track)
        untimed = [block for block in blocks if _start(block) is None]
        if not untimed:
            if not _in_order(blocks):
                _drop_track(track, changes, "a <track> out of order of time has no equivalent in the target version")
            continue
        if len(untimed) == len(blocks):
            _drop_track(track, changes, "a <track> without times has no equivalent in the target version")
            continue
        timed = [block for block in blocks if _start(block) is not None]
        if not _in_order(timed):
            _drop_track(track, changes, "a <track> out of order of time has no equivalent in the target version")
            continue
        for block in untimed:
            changes.record(
                "dropped", block[0], "a cue block without a start time has no equivalent in the target version"
            )
        for block in untimed:
            _remove_block(track, block)


def _drop_track(track: etree._Element, changes: Changes, message: str) -> None:
    changes.record("dropped", track, message)
    remove_keeping_tail(track)


def _cue_blocks(track: etree._Element) -> list[list[etree._Element]]:
    """The cue blocks of ``track``: each a <bdiv> and the elements after it, up to the next <bdiv>."""
    blocks: list[list[etree._Element]] = []
    for child in track:
        if is_element(child) and local_name(child) == "bdiv":
            blocks.append([child])
        elif blocks:
            blocks[-1].append(child)
    return blocks


def _start(block: list[etree._Element]) -> int | None:
    """The start time of a cue block in milliseconds, or None if it has none."""
    total, seen_seconds = 0, False
    for element in block[1:]:
        name = local_name(element) if is_element(element) else None
        if name not in _UNITS or (seen_seconds and name != "msecs"):
            break
        total += _UNITS[name] * int(element.get("value", "0"))
        if name == "msecs":
            break
        seen_seconds = seen_seconds or name == "seconds"
    return total if seen_seconds else None


def _in_order(blocks: list[list[etree._Element]]) -> bool:
    """Whether the cue blocks are in non-decreasing order of start time, and their chapters in strictly increasing
    order."""
    starts = [_start(block) or 0 for block in blocks]
    chapters = [
        start
        for start, block in zip(starts, blocks, strict=True)
        if any(is_element(e) and local_name(e) == "chapter" for e in block)
    ]
    return all(a <= b for a, b in pairwise(starts)) and all(a < b for a, b in pairwise(chapters))


def _remove_block(track: etree._Element, block: list[etree._Element]) -> None:
    """Remove a cue block with its text, keeping the layout before the next one."""
    tail = block[-1].tail or ""
    layout = tail[len(tail.rstrip(_WHITESPACE)) :]
    previous = block[0].getprevious()
    before = (previous.tail if previous is not None else track.text) or ""
    merged = before.rstrip(_WHITESPACE) + layout or None
    if previous is not None:
        previous.tail = merged
    else:
        track.text = merged
    for element in block:
        track.remove(element)
