"""Steps from the development head to the newest released spec version (internal).

Every addition to the head schema that the previous version cannot express adds its rule here.
At release, ``utils/prepare_release.py`` renames this module to ``v<new>_to_<previous>.py`` and
creates a fresh, empty one. Do not mention version numbers in the messages for that reason.
"""

from __future__ import annotations

from itertools import groupby

from lxml import etree

from doclang.migration._tree import Changes, is_element, local_name, remove_keeping_tail

_DEFAULT_RESOLUTION = 512


def migrate(root: etree._Element, changes: Changes) -> None:
    width, height = _default_resolution(root)
    blocks = [
        locations
        for element in root.iter()
        if is_element(element)
        for is_location, run in groupby(
            (c for c in element if is_element(c)), key=lambda c: local_name(c) == "location"
        )
        if is_location and len(locations := list(run)) in (4, 8)
    ]
    for locations in blocks:
        if len(locations) == 8:
            _quad_to_box(locations, width, height, changes)
            del locations[4:]
        _clamp(locations, width, height, changes)
    surfaces = [e for e in root.iter() if is_element(e) and local_name(e) == "surface"]
    for surface in surfaces:
        changes.record("mapped", surface, "surface mapped to group")
    for surface in surfaces:
        surface.tag = etree.QName(etree.QName(surface).namespace, "group").text


def _default_resolution(root: etree._Element) -> tuple[int, int]:
    for head in (c for c in root if is_element(c) and local_name(c) == "head"):
        for resolution in (c for c in head if is_element(c) and local_name(c) == "default_resolution"):
            width = resolution.get("width")
            height = resolution.get("height")
            return (
                int(width) if width is not None else _DEFAULT_RESOLUTION,
                int(height) if height is not None else _DEFAULT_RESOLUTION,
            )
        break
    return _DEFAULT_RESOLUTION, _DEFAULT_RESOLUTION


def _resolution(location: etree._Element, default: int) -> int:
    resolution = location.get("resolution")
    return int(resolution) if resolution is not None else default


def _quad_to_box(locations: list[etree._Element], width: int, height: int, changes: Changes) -> None:
    """A block of 8 locations (a quadrilateral) becomes a block of 4 (its upright bounding box): each bound takes the
    value and resolution of the corner coordinate that sets it."""
    changes.record("mapped", locations[0].getparent(), "quadrilateral location mapped to its upright bounding box")

    def norm(location: etree._Element, default: int) -> float:
        return int(location.get("value")) / _resolution(location, default)

    xs, ys = locations[0::2], locations[1::2]
    bounds = (
        min(xs, key=lambda x: norm(x, width)),
        min(ys, key=lambda y: norm(y, height)),
        max(xs, key=lambda x: norm(x, width)),
        max(ys, key=lambda y: norm(y, height)),
    )
    picked = [(bound.get("value"), bound.get("resolution")) for bound in bounds]
    for location, (value, resolution) in zip(locations[:4], picked):
        location.set("value", value)
        if resolution is None:
            location.attrib.pop("resolution", None)
        else:
            location.set("resolution", resolution)
    for location in locations[4:]:
        remove_keeping_tail(location)


def _clamp(locations: list[etree._Element], width: int, height: int, changes: Changes) -> None:
    """A location value outside the page is moved onto its nearest edge."""
    for index, location in enumerate(locations):
        limit = _resolution(location, width if index % 2 == 0 else height)
        value = int(location.get("value"))
        clamped = min(max(value, 0), limit - 1)
        if clamped != value:
            changes.record("mapped", location, f"location value {value} outside the page moved onto its edge")
            location.set("value", str(clamped))
