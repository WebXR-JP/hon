#!/usr/bin/env python3
"""Regenerate the editable beginner book and reusable learning templates."""
from pathlib import Path
from learning_book import build
from learning_templates import build_templates
root=Path(__file__).resolve().parents[1]
doc,manifest=build(root)
build_templates(root,doc,manifest)
