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


def migrate(root: etree._Element, changes: Changes) -> None:
    _time_tracks(root, changes)
    _wrap_track_groups(root, changes)


def _wrap_track_groups(root: etree._Element, changes: Changes) -> None:
    """Preserve structured transcript groups inside markers allowed by the target schema."""
    groups = list(root.iterfind(".//{*}track/{*}group"))
    for group in groups:
        changes.record("mapped", group, "a transcript <group> was wrapped in a <marker> allowed in the target version")
    for group in groups:
        track = group.getparent()
        marker = track.makeelement(etree.QName(etree.QName(group).namespace, "marker"))
        marker.tail, group.tail = group.tail, None
        track.replace(group, marker)
        marker.append(group)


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
