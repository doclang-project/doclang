"""Typed records returned by the native DCLX and traversal APIs."""

from __future__ import annotations

from typing import TypedDict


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
