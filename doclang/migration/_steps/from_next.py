"""Steps from the development head to the newest released spec version (internal).

Every addition to the head schema that the previous version cannot express adds its rule here.
At release, ``utils/prepare_release.py`` renames this module to ``v<new>_to_<previous>.py`` and
creates a fresh, empty one. Do not mention version numbers in the messages for that reason.
"""

from __future__ import annotations

from lxml import etree

from doclang.migration._tree import Changes, is_element, local_name, unwrap


def migrate(root: etree._Element, changes: Changes) -> None:
    """A <redaction> has no equivalent in the target: it is unwrapped into its content."""
    redactions = [e for e in root.iter() if is_element(e) and local_name(e) == "redaction"]
    for redaction in redactions:
        changes.record("dropped", redaction, "<redaction> has no equivalent in the target version and was unwrapped")
    for redaction in reversed(redactions):  # inner ones first
        unwrap(redaction)
