"""Expose the actual persistent co-op state to standalone C regression harnesses."""
import re

def declaration(source):
    return re.search(r'static struct \{\n struct \{.*?\} coop;',source,re.S).group()
