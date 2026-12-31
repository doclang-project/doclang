"""Typed records returned by the native DCLX and traversal APIs."""

from __future__ import annotations

from typing import TypedDict

Quad = tuple[tuple[int, int], tuple[int, int], tuple[int, int], tuple[int, int]]
"""Clockwise corners starting at the upright content's top left, in raw coordinates."""


class ElementHead(TypedDict):
    heading_level: int | None
    has_level: bool
    thread_id: int | None
    label: str
    has_label: bool
    content_layer: str
    has_layer: bool
    source_uri: str | None
    description: str | None


class PropertyChange(TypedDict):
    xpath: str
    property: str
    before: str | None
    after: str | None


class PartInfo(TypedDict):
    part_path: str
    mimetype: str
    name: str | None
    metadata_path: str | None
    size: int
    compressed_size: int | None
    compression_method: int | None
    crc32: int | None


class ValidationIssue(TypedDict):
    code: str
    severity: str
    phase: str
    spec_version: str
    part: str
    xpath: str
    line: int | None
    column: int | None
    message: str


class DoclangNodeRecord(TypedDict):
    xpath: str
    parent_xpath: str
    name: str
    text: str
    truncated: bool
    page: int
    bbox: tuple[tuple[float, float], tuple[float, float]] | None


class DclxIssue(TypedDict):
    code: str
    path: str
    message: str


class DclxReport(TypedDict):
    ok: bool
    errors: list[DclxIssue]
    warnings: list[DclxIssue]


class PropertyRecord(TypedDict):
    type: str
    xpath: str
    label: str
    confidence: float


class InstanceRecord(TypedDict):
    type: str
    subtype: str
    xpath: str
    conf: float
    ehash: int
    ihash: int
    char_i: int
    char_j: int
    name: str
    original: str


class EntityRecord(TypedDict):
    type: str
    subtype: str
    name: str
    ehash: int
    count: int


class RelationRecord(TypedDict):
    name: str
    conf: float
    hash_i: int
    hash_j: int
