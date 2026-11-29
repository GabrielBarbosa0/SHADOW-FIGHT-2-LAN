"""Read-only semantic comparison of two locally supplied users.xml snapshots.

No ADB access, no save writes, no ignored fields. Differences must be reviewed;
an unchanged snapshot alone does not prove that the game flushed its save.
"""
import argparse
import xml.etree.ElementTree as ET
from pathlib import Path


def snapshot(path):
    result = {}

    def visit(node, prefix):
        result[prefix + '/#element'] = True
        for key, value in node.attrib.items():
            result[prefix + '/@' + key] = value
        if node.text and node.text.strip():
            result[prefix + '/#text'] = node.text.strip()
        counts = {}
        for child in node:
            identity = next((f'{k}={child.attrib[k]}' for k in ('IDS', 'Name', 'ID')
                             if k in child.attrib), '')
            label = child.tag + '[' + identity + ']'
            counts[label] = counts.get(label, 0) + 1
            visit(child, prefix + '/' + label + f'#{counts[label]}')

    root = ET.parse(path).getroot()
    visit(root, root.tag)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('before', type=Path)
    parser.add_argument('after', type=Path)
    args = parser.parse_args()
    before, after = snapshot(args.before), snapshot(args.after)
    changed = [key for key in sorted(before.keys() | after.keys())
               if before.get(key) != after.get(key)]
    for key in changed:
        print(f'{key}: {before.get(key)!r} -> {after.get(key)!r}')
    print(f'{len(changed)} semantic differences; {len(before)} -> {len(after)} fields.')
    raise SystemExit(bool(changed))


if __name__ == '__main__':
    main()
