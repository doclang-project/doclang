"""Steps from the development head to the newest released spec version (internal).

Every addition to the head schema that the previous version cannot express adds its rule here.
At release, ``utils/prepare_release.py`` renames this module to ``v<new>_to_<previous>.py`` and
creates a fresh, empty one. Do not mention version numbers in the messages for that reason.
"""

from __future__ import annotations

from lxml import etree

from doclang.migration._tree import Changes, is_element, local_name, remove_keeping_tail


def migrate(root: etree._Element, changes: Changes) -> None:
    _reduce_track_classes(root, changes)


def _reduce_track_classes(root: etree._Element, changes: Changes) -> None:
    """A <track> has a class now; in the target, every track is timed. An untimed track is dropped, as its cue blocks
    have no timestamps to give; the class of a timed track is removed."""
    dropped: list[etree._Element] = []
    for track in [e for e in root.iter() if is_element(e) and local_name(e) == "track" and "class" in e.attrib]:
        if track.get("class") == "untimed":
            changes.record("dropped", track, "an untimed <track> has no equivalent in the target version")
            dropped.append(track)
        else:
            changes.record("mapped", track, "class of a timed <track> removed (all tracks are timed in the target)")
            del track.attrib["class"]
    for track in dropped:
        remove_keeping_tail(track)
