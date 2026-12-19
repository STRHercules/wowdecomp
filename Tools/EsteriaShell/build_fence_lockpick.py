"""Add Underbelly Lockpick to copies of the additive item tables. Package the
matching Addons/EsteriaWanted/INV_Esteria_Lockpick.blp under Interface/Icons.
"""

import argparse
from pathlib import Path
import struct


HEADER = struct.Struct("<4s4I")
ICON = b"INV_Esteria_Lockpick\0"


def append_record(data, record, icon=False):
    magic, count, fields, stride, size = HEADER.unpack_from(data)
    end = HEADER.size + count * stride
    row = struct.Struct(f"<{len(record)}I")
    if (magic, fields, stride) != (b"WDBC", len(record), row.size) or end + size != len(data):
        raise ValueError("Unexpected item table layout")
    for existing in row.iter_unpack(data[HEADER.size:end]):
        if existing[0] != record[0]:
            continue
        if icon:
            offset = existing[5]
            if data[end + offset:end + offset + len(ICON)] != ICON:
                raise ValueError("Display ID already assigned")
            record[5] = offset
        if tuple(record) != existing:
            raise ValueError(f"ID {record[0]} already assigned")
        return data
    if icon:
        record[5] = size
    extra = ICON if icon else b""
    header = HEADER.pack(magic, count + 1, fields, stride, size + len(extra))
    return header + data[HEADER.size:end] + row.pack(*record) + data[end:] + extra


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("base", type=Path, help="Active additive registry")
    parser.add_argument("output", type=Path, help="New staging directory")
    args = parser.parse_args()
    tables = {
        "item.dbc": append_record((args.base / "item.dbc").read_bytes(),
                                  [951077, 15, 0, 0xFFFFFFFF, 0, 951074, 0, 0]),
        "itemdisplayinfo.dbc": append_record((args.base / "itemdisplayinfo.dbc").read_bytes(),
                                             [951074] + [0] * 24, icon=True),
    }
    args.output.mkdir()
    for name, payload in tables.items():
        (args.output / name).write_bytes(payload)


if __name__ == "__main__":
    main()
