import argparse
import datetime
import hashlib
import os
import re
import struct
import subprocess
import sys
from dataclasses import dataclass, replace
from pathlib import Path

POLYNOMIAL = 0x04C10DB7
IMAGE_SIZE = 0x500004
FW_SIZE = 0x44C000
HEADER_SIZE = 0x200
OUTER_HEADER_SIZE = 0x1F8
MAGIC = b"RKnanoFW"
MAGIC_OFFSET = 0x1F8
FW_SIZE_OFFSET = 0x1F4
CODE_BASE = 0x03050000
OVERLAY_OFFSET = 0x200000
OVERLAY_BASE = 0x0307A000
OVERLAY_CAPACITY = 0x15000
OVERLAY_HEADER_SIZE = 16
OVERLAY_MAGIC = b"EOVL"
USB_OVERLAY_OFFSET = 0x43C000
USB_OVERLAY_CAPACITY = 0x10000
USB_OVERLAY_MAGIC = b"EUSB"
CORE1_MP3_OFFSET = 0x240000
CORE1_FLAC_OFFSET = 0x280000
CORE1_AAC_OFFSET = 0x2A0200
CORE1_OPUS_OFFSET = 0x218000
CORE1_VORBIS_OFFSET = 0x429000
RESIDENT_OFFSET = 0x238200
RESIDENT_BASE = 0x0309A800
RESIDENT_CAPACITY = 0x4800
RESIDENT_HEADER_SIZE = 16
RESIDENT_MAGIC = b"ERES"
NP_FACES_OFFSET = RESIDENT_OFFSET + RESIDENT_CAPACITY
NP_FACES_BASE = 0x0308BA00
NP_FACES_CAPACITY = 0x3600
NP_FACES_END = NP_FACES_BASE + NP_FACES_CAPACITY
NP_FACES_HEADER_SIZE = 16
NP_FACES_MAGIC = b"ENPF"
NP_FACES_SOURCES = "/src/np_faces/"
NP_FACES_SANCTIONED_SOURCE = "/platform/device/board/overlay.c"
NP_FACES_SANCTIONED_TABLES = ("NP_FACES_OVERLAY", "STARTUP_OVERLAY")
STARTUP_OFFSET = OVERLAY_OFFSET + OVERLAY_CAPACITY
STARTUP_CAPACITY = CORE1_OPUS_OFFSET - STARTUP_OFFSET
STARTUP_HEADER_SIZE = 16
STARTUP_MAGIC = b"ESTP"
STARTUP_SECTION = ".startup"
USB_OVERLAY_WINDOW = NP_FACES_BASE - OVERLAY_BASE
CORE1_MODULE_CAPACITY = 0x20000
CORE1_MODULE_HEADER_SIZE = 512
CORE1_MODULE_MAGIC = b"EC1M"
GLYPH_TABLE_OFFSET = 0x2C0000
GLYPH_TABLE_MAGIC = b"EGPT"
CORE1_AAC_CAPACITY = GLYPH_TABLE_OFFSET - CORE1_AAC_OFFSET - CORE1_MODULE_HEADER_SIZE
CORE1_VORBIS_CAPACITY = USB_OVERLAY_OFFSET - CORE1_VORBIS_OFFSET - CORE1_MODULE_HEADER_SIZE
GLYPH_TABLE_SIZE = 512
GLYPH_FACE_LIMIT = (GLYPH_TABLE_SIZE - 8) // 8
GLYPH_PAYLOAD_LIMIT = 0x30000
GLYPH_REGIONS = (
    (GLYPH_PAYLOAD_LIMIT, OVERLAY_OFFSET),
    (GLYPH_TABLE_OFFSET + GLYPH_TABLE_SIZE, CORE1_VORBIS_OFFSET),
    (CORE1_MP3_OFFSET + CORE1_MODULE_HEADER_SIZE + CORE1_MODULE_CAPACITY, CORE1_FLAC_OFFSET),
)
TABLE_CAPACITY = 91
TABLE_OFFSET = 0x208
ROW = struct.Struct("<4I")
PAYLOAD_OFFSET = TABLE_OFFSET + TABLE_CAPACITY * ROW.size
CODE_OFFSET = PAYLOAD_OFFSET + TABLE_CAPACITY * ROW.size
MARKER_OFFSET = FW_SIZE + HEADER_SIZE
MARKER_SIZE = 8
ROW0_TARGET = 0x03050B68
ROW2 = (0x03078CD0, 0x03079DCC, 4, 0)
CODE_LIMIT = 0x030771D4
DATA_BASE = 0x03004000
DATA_LIMIT = 0x0304C000
ENTRY_VECTOR_SIZE = 8
MAX_DATA_SIZE = 180
LOADED_LIMIT = 437600
DATE_OFFSET = 0x00
BRAND_OFFSET = 0x10
BUILD_TAG_OFFSET = 0x30
FW1_END_OFFSET = 0x80
TEXT_FIELD_SIZE = 8
VERSION_OFFSET = 0x004
HEADER_MAGIC_OFFSET = 0x00C
HEADER_MAGIC = 0x76543210
SECTOR_FIELDS_OFFSET = 0x050
SECTOR_FIELDS = (4, 0x200, 0, 0x200, 0, 0x200, 0, 0x200)
FIELD_19C_OFFSET = 0x19C
FIELD_19C = 1
DEFAULT_VERSION = (0, 9, 0)
ELF_IDENT = b"\x7fELF\x01\x01"
ELF_HEADER = struct.Struct("<16sHHIIIIIHHHHHH")
ELF_SECTION = struct.Struct("<10I")
ELF_SYMBOL = struct.Struct("<IIIBBH")
SHT_SYMTAB = 2
STB_GLOBAL = 1
STB_WEAK = 2
STT_OBJECT = 1
STT_FUNC = 2
SHN_UNDEF = 0
SHN_ABS = 0xFFF1
SHF_ALLOC = 2
SHT_NOBITS = 8
FIRMWARE_SECTIONS = (".code", ".data", ".bss", ".resident", ".np_faces", STARTUP_SECTION)


class ImageError(Exception):
    pass


@dataclass(frozen=True)
class Firmware:
    code: bytes
    data: bytes
    bss_size: int
    resident: bytes = b""
    np_faces: bytes = b""
    sanctioned: tuple = ()
    regions: tuple = ()
    startup: bytes = b""


@dataclass(frozen=True)
class ImageParts:
    header: bytes
    rows: tuple
    payload: bytes
    marker: bytes
    overlay: bytes = b""
    core1_mp3: bytes = b""
    core1_flac: bytes = b""
    glyph_faces: tuple = ()
    core1_aac: bytes = b""
    core1_opus: bytes = b""
    resident: bytes = b""
    usb_overlay: bytes = b""
    np_faces: bytes = b""
    startup: bytes = b""
    core1_vorbis: bytes = b""


@dataclass(frozen=True)
class Board:
    """The geometry and file names of one player's image.

    `copies` are identical copies of the image written beside it, `slot_name` the raw slot
    bytes (the image without its CRC trailer) for Rockusb tools, `card_name` the same bytes
    for the card, and `strict` turns on the installer geometry and region checks.
    """
    name: str
    fw_size: int
    image_size: int
    row2: tuple = ()
    copies: tuple = ()
    slot_name: str = ""
    card_name: str = ""
    sums_name: str = ""
    strict: bool = False


ECHO_MINI = Board("echo-mini", FW_SIZE, IMAGE_SIZE, row2=ROW2)
NEO_FW_SIZE = 0xC94000
NEO_SLOT_SIZE = 0xD00000
NEO = Board("neo", NEO_FW_SIZE, NEO_SLOT_SIZE + 4, copies=("RKNANOFW.IMG",),
            slot_name="neo_slot.bin", card_name=".echo/neo_image.bin",
            sums_name="SHA256SUMS.txt", strict=True)
BOARDS = {board.name: board for board in (ECHO_MINI, NEO)}
SECTOR_SIZE = 512


def crc_table():
    table = []
    for index in range(256):
        value = index << 24
        for _ in range(8):
            value = (value << 1) ^ POLYNOMIAL if value & 0x80000000 else value << 1
            value &= 0xFFFFFFFF
        table.append(value)
    return table


CRC_TABLE = crc_table()
ZERO_RUN = re.compile(rb"\x00{256,}")


def crc_bytes(value, data):
    for byte in data:
        value = ((value << 8) & 0xFFFFFFFF) ^ CRC_TABLE[(value >> 24) ^ byte]
    return value


def apply_matrix(matrix, value):
    result = 0
    for column in matrix:
        if value & 1:
            result ^= column
        value >>= 1
    return result


def zero_powers(count):
    matrix = [crc_bytes(1 << bit, b"\x00") for bit in range(32)]
    powers = []
    for _ in range(count):
        powers.append(matrix)
        matrix = [apply_matrix(matrix, column) for column in matrix]
    return powers


ZERO_POWERS = zero_powers(32)


def crc_zeros(value, count):
    for matrix in ZERO_POWERS:
        if not count:
            break
        if count & 1:
            value = apply_matrix(matrix, value)
        count >>= 1
    return value


def crc32(data):
    data = memoryview(data).cast("B")
    value, position = 0, 0
    for run in ZERO_RUN.finditer(data):
        value = crc_bytes(value, data[position:run.start()])
        value = crc_zeros(value, run.end() - run.start())
        position = run.end()
    return crc_bytes(value, data[position:])


def fw_end(fw_size):
    return (fw_size + 0x104000) // 0x100000 * 0x100000


def word(data, offset):
    return struct.unpack_from("<I", data, offset)[0]


def check_geometry(board):
    """The installer reads the header copy by sector and copies fw_end(fw size) bytes."""
    if board.fw_size % SECTOR_SIZE:
        raise ImageError(f"the header copy at {board.fw_size:#x} is not sector aligned")
    if fw_end(board.fw_size) + 4 != board.image_size:
        raise ImageError(f"the fw size {board.fw_size:#x} rounds to {fw_end(board.fw_size):#x}, "
                         f"not the {board.image_size - 4:#x} bytes the {board.name} copies")


def placed_regions(parts):
    """(label, start, end) of every region the image will hold, in file offsets."""
    regions = [("code and data", PAYLOAD_OFFSET, PAYLOAD_OFFSET + len(parts.payload))]
    headed = (("rescan overlay", parts.overlay, OVERLAY_OFFSET),
              ("USB overlay", parts.usb_overlay, USB_OVERLAY_OFFSET),
              ("resident tables", parts.resident, RESIDENT_OFFSET),
              ("Now Playing faces", parts.np_faces, NP_FACES_OFFSET),
              ("start-up code", parts.startup, STARTUP_OFFSET))
    regions += [(label, offset, offset + len(content))
                for label, content, offset in headed if content]
    programs = (("core 1 MP3", parts.core1_mp3, CORE1_MP3_OFFSET),
                ("core 1 FLAC", parts.core1_flac, CORE1_FLAC_OFFSET),
                ("core 1 AAC", parts.core1_aac, CORE1_AAC_OFFSET),
                ("core 1 Opus", parts.core1_opus, CORE1_OPUS_OFFSET),
                ("core 1 Vorbis", parts.core1_vorbis, CORE1_VORBIS_OFFSET))
    regions += [(label, offset, offset + CORE1_MODULE_HEADER_SIZE + len(program))
                for label, program, offset in programs if program]
    if parts.glyph_faces:
        regions.append(("glyph table", GLYPH_TABLE_OFFSET, GLYPH_TABLE_OFFSET + GLYPH_TABLE_SIZE))
        sizes = [len(face) for face in parts.glyph_faces]
        regions += [(f"glyph face {index + 1}", offset, offset + size)
                    for index, (offset, size) in enumerate(zip(glyph_face_offsets(sizes), sizes))
                    if size]
    return regions


def check_regions(regions, fw_size):
    for label, start, end in regions:
        if end > fw_size:
            raise ImageError(f"the {label} ({start:#x}-{end:#x}) reaches the header copy "
                             f"at {fw_size:#x}")


def assemble(parts, board=ECHO_MINI):
    if len(parts.header) != OUTER_HEADER_SIZE or len(parts.marker) != MARKER_SIZE:
        raise ImageError("header or marker has the wrong size")
    if len(parts.rows) != TABLE_CAPACITY:
        raise ImageError(f"the scatter table needs {TABLE_CAPACITY} rows")
    if PAYLOAD_OFFSET + len(parts.payload) > board.fw_size:
        raise ImageError("the payload overlaps the header copy")
    if board.strict:
        check_geometry(board)
        check_regions(placed_regions(parts), board.fw_size)
    image = bytearray(board.image_size)
    image[:OUTER_HEADER_SIZE] = parts.header
    image[MAGIC_OFFSET:MAGIC_OFFSET + len(MAGIC)] = MAGIC
    struct.pack_into("<II", image, MAGIC_OFFSET + len(MAGIC), CODE_BASE, TABLE_CAPACITY)
    for index, row in enumerate(parts.rows):
        ROW.pack_into(image, TABLE_OFFSET + index * ROW.size, *row)
    image[PAYLOAD_OFFSET:PAYLOAD_OFFSET + len(parts.payload)] = parts.payload
    image[board.fw_size:board.fw_size + HEADER_SIZE] = image[:HEADER_SIZE]
    marker_offset = board.fw_size + HEADER_SIZE
    image[marker_offset:marker_offset + MARKER_SIZE] = parts.marker
    place_overlay(image, parts, parts.overlay, OVERLAY_OFFSET, OVERLAY_CAPACITY, OVERLAY_MAGIC)
    place_overlay(image, parts, parts.usb_overlay, USB_OVERLAY_OFFSET, USB_OVERLAY_CAPACITY,
                  USB_OVERLAY_MAGIC)
    place_resident(image, parts)
    place_np_faces(image, parts)
    place_startup(image, parts)
    place_core1_module(image, parts.core1_mp3, CORE1_MP3_OFFSET)
    place_core1_module(image, parts.core1_flac, CORE1_FLAC_OFFSET)
    place_core1_module(image, parts.core1_aac, CORE1_AAC_OFFSET, CORE1_AAC_CAPACITY)
    place_core1_module(image, parts.core1_opus, CORE1_OPUS_OFFSET)
    place_core1_module(image, parts.core1_vorbis, CORE1_VORBIS_OFFSET, CORE1_VORBIS_CAPACITY)
    place_glyph_faces(image, parts)
    end = fw_end(board.fw_size)
    struct.pack_into("<I", image, end, crc32(image[:end]))
    return bytes(image)


def place_overlay(image, parts, overlay, offset, capacity, magic):
    if not overlay:
        return
    if len(overlay) > capacity or len(overlay) < OVERLAY_HEADER_SIZE:
        raise ImageError(f"the overlay must be {OVERLAY_HEADER_SIZE} to {capacity:#x} bytes")
    if PAYLOAD_OFFSET + len(parts.payload) > offset:
        raise ImageError("the payload reaches the overlay")
    header = magic + struct.pack("<III", len(overlay), crc32(overlay[OVERLAY_HEADER_SIZE:]),
                                 code_crc(parts))
    image[offset:offset + len(overlay)] = header + overlay[OVERLAY_HEADER_SIZE:]


def code_crc(parts):
    start = CODE_OFFSET - PAYLOAD_OFFSET
    return crc32(parts.payload[start:start + parts.rows[0][2]])


def place_headed(image, parts, section):
    content, offset, capacity, magic, label = section
    if not content:
        return
    if len(content) > capacity or len(content) < RESIDENT_HEADER_SIZE:
        raise ImageError(f"the {label} must be {RESIDENT_HEADER_SIZE} to {capacity:#x} bytes")
    header = magic + struct.pack("<III", len(content), crc32(content[RESIDENT_HEADER_SIZE:]),
                                 code_crc(parts))
    image[offset:offset + len(content)] = header + content[RESIDENT_HEADER_SIZE:]


def place_resident(image, parts):
    place_headed(image, parts, (parts.resident, RESIDENT_OFFSET, RESIDENT_CAPACITY,
                                RESIDENT_MAGIC, "resident tables"))


def place_np_faces(image, parts):
    place_headed(image, parts, (parts.np_faces, NP_FACES_OFFSET, NP_FACES_CAPACITY,
                                NP_FACES_MAGIC, "Now Playing faces"))


def place_startup(image, parts):
    place_headed(image, parts, (parts.startup, STARTUP_OFFSET, STARTUP_CAPACITY,
                                STARTUP_MAGIC, "start-up code"))


def place_core1_module(image, program, offset, capacity=CORE1_MODULE_CAPACITY):
    if not program:
        return
    if len(program) > capacity:
        raise ImageError(f"the core 1 program must fit {capacity:#x} bytes")
    header = CORE1_MODULE_MAGIC + struct.pack("<III", len(program), crc32(program), 0)
    start = offset + CORE1_MODULE_HEADER_SIZE
    image[offset:offset + len(header)] = header
    image[start:start + len(program)] = program


def glyph_face_offsets(sizes):
    """Image offsets for faces of these sizes: largest first, first fit, 512-byte aligned."""
    free = [list(region) for region in GLYPH_REGIONS]
    offsets = [0] * len(sizes)
    for index in sorted(range(len(sizes)), key=lambda item: -sizes[item]):
        if sizes[index] == 0:
            continue
        for region in free:
            if region[1] - region[0] >= sizes[index]:
                offsets[index] = region[0]
                region[0] += (sizes[index] + 511) // 512 * 512
                break
        else:
            raise ImageError(f"glyph face {index + 1} ({sizes[index]:,} bytes) doesn't fit the image")
    return offsets


def place_glyph_faces(image, parts):
    faces = parts.glyph_faces
    if not faces:
        return
    if len(faces) > GLYPH_FACE_LIMIT:
        raise ImageError(f"the glyph table holds at most {GLYPH_FACE_LIMIT} faces")
    if PAYLOAD_OFFSET + len(parts.payload) > GLYPH_PAYLOAD_LIMIT:
        raise ImageError("the payload reaches the glyph packs")
    offsets = glyph_face_offsets([len(face) for face in faces])
    table = bytearray(GLYPH_TABLE_SIZE)
    struct.pack_into("<4sI", table, 0, GLYPH_TABLE_MAGIC, len(faces))
    for index, (face, offset) in enumerate(zip(faces, offsets)):
        struct.pack_into("<II", table, 8 + 8 * index, offset, len(face))
        image[offset:offset + len(face)] = face
    image[GLYPH_TABLE_OFFSET:GLYPH_TABLE_OFFSET + GLYPH_TABLE_SIZE] = table


def glyph_faces_in(image):
    """The faces an image's glyph table lists, as bytes (empty for an empty face)."""
    magic, count = struct.unpack_from("<4sI", image, GLYPH_TABLE_OFFSET)
    if magic != GLYPH_TABLE_MAGIC:
        return []
    entries = [struct.unpack_from("<II", image, GLYPH_TABLE_OFFSET + 8 + 8 * index)
               for index in range(count)]
    return [image[offset:offset + size] for offset, size in entries]


def split_image(image, board=ECHO_MINI):
    rows = tuple(ROW.unpack_from(image, TABLE_OFFSET + index * ROW.size)
                 for index in range(TABLE_CAPACITY))
    marker_offset = board.fw_size + HEADER_SIZE
    return ImageParts(header=image[:OUTER_HEADER_SIZE], rows=rows,
                      payload=image[PAYLOAD_OFFSET:board.fw_size],
                      marker=image[marker_offset:marker_offset + MARKER_SIZE])


def thumb_branch_target(address, first, second):
    """Where a 32-bit Thumb B.W, BL or B<cond>.W at `address` goes, or None for anything else."""
    if first & 0xF800 != 0xF000:
        return None
    sign, low = first >> 10 & 1, (second & 0x7FF) << 1
    if second & 0xD000 in (0x9000, 0xD000):
        first_bit, second_bit = 1 ^ (second >> 13 & 1 ^ sign), 1 ^ (second >> 11 & 1 ^ sign)
        offset = sign << 24 | first_bit << 23 | second_bit << 22 | (first & 0x3FF) << 12 | low
        width = 25
    elif second & 0xD000 == 0x8000 and first >> 6 & 0xF < 0xE:
        offset = (sign << 20 | (second >> 11 & 1) << 19 | (second >> 13 & 1) << 18
                  | (first & 0x3F) << 12 | low)
        width = 21
    else:
        return None
    return address + 4 + offset - (1 << width if offset >> (width - 1) else 0)


def in_np_faces(address):
    return NP_FACES_BASE <= address < NP_FACES_END


def code_runs(code, regions):
    """(start, stop, kind) for each stretch of `code` between mapping symbols; "t" is Thumb code."""
    end = CODE_BASE + len(code)
    marks = sorted(regions)
    if not marks or marks[0][0] > CODE_BASE:
        marks.insert(0, (CODE_BASE, "t"))
    stops = [mark[0] for mark in marks[1:]] + [end]
    return [(start, min(stop, end), kind) for (start, kind), stop in zip(marks, stops)
            if start < end]


def window_branches(code, regions=()):
    """Addresses of the instructions in `code` that branch into the Now Playing faces region.

    Decoding starts at each Thumb run and steps by whole instructions, so the second half of a
    32-bit instruction is never read as one of its own.
    """
    found = []
    for start, stop, kind in code_runs(code, regions):
        address = start
        while kind == "t" and address + 4 <= stop:
            first, second = struct.unpack_from("<HH", code, address - CODE_BASE)
            target = thumb_branch_target(address, first, second)
            if target is not None and in_np_faces(target):
                found.append(address)
            address += 4 if first >> 11 in (0x1D, 0x1E, 0x1F) else 2
    return found


def window_literals(code, sanctioned, regions=()):
    """Addresses of the aligned data words in `code` that point into the faces region."""
    found = []
    for start, stop, kind in code_runs(code, regions):
        first = (start + 3) & ~3
        for address in range(first, stop - 3, 4) if kind == "d" else ():
            value = struct.unpack_from("<I", code, address - CODE_BASE)[0]
            if in_np_faces(value) and not any(low <= address < high for low, high in sanctioned):
                found.append(address)
    return found


def check_window_references(code, sanctioned=(), regions=()):
    """The code window must never call or point into the lazily loaded Now Playing faces."""
    branches = window_branches(code, regions)
    literals = window_literals(code, sanctioned, regions)
    if branches or literals:
        raise ImageError("the code window refers into the Now Playing faces region "
                         f"{NP_FACES_BASE:#010x}-{NP_FACES_END:#010x}: "
                         + ", ".join(f"{address:#010x}" for address in sorted(branches + literals)))



def check_firmware(firmware):
    code, data = firmware.code, firmware.data
    if len(code) % 4 or len(data) % 4:
        raise ImageError("code and data must be multiples of 4 bytes")
    if len(code) < ENTRY_VECTOR_SIZE or len(data) < ENTRY_VECTOR_SIZE:
        raise ImageError("code and data must each start with an 8-byte vector table")
    if len(data) > MAX_DATA_SIZE:
        raise ImageError(f".data is {len(data)} bytes; only up to {MAX_DATA_SIZE} is proven")
    if firmware.resident and (len(firmware.resident) % 4 or
                              len(firmware.resident) < RESIDENT_HEADER_SIZE):
        raise ImageError("the resident tables must start with a 16-byte header, in whole words")
    if firmware.np_faces and (len(firmware.np_faces) % 4 or
                              len(firmware.np_faces) < NP_FACES_HEADER_SIZE):
        raise ImageError("the Now Playing faces must start with a 16-byte header, in whole words")
    if firmware.startup and (len(firmware.startup) % 4 or
                             len(firmware.startup) < STARTUP_HEADER_SIZE):
        raise ImageError("the start-up code must start with a 16-byte header, in whole words")
    check_window_references(code, firmware.sanctioned, firmware.regions)
    stack, reset = struct.unpack_from("<II", data)
    if stack != DATA_BASE:
        raise ImageError(f"the entry stack must be {DATA_BASE:#010x}")
    if not reset & 1:
        raise ImageError("the reset handler needs the Thumb bit")
    if not CODE_BASE <= reset & ~1 < CODE_BASE + len(code):
        raise ImageError("the reset handler must be inside the code block")
    if struct.unpack_from("<II", code) != (stack, reset):
        raise ImageError("the code vector table must match the entry vector")
    if ROW0_TARGET + len(code) > CODE_LIMIT:
        raise ImageError(f"code is {len(code)} bytes and would reach {CODE_LIMIT:#010x}")
    if DATA_BASE + len(data) + firmware.bss_size > DATA_LIMIT:
        raise ImageError(f".data and .bss would pass {DATA_LIMIT:#010x}")
    loaded = len(code) + len(data) + firmware.bss_size
    if loaded > LOADED_LIMIT:
        raise ImageError(f"code, .data and .bss come to {loaded:,} bytes; "
                         f"only up to {LOADED_LIMIT:,} is proven to start")


def text_field(text, name):
    try:
        encoded = text.encode("ascii")
    except UnicodeEncodeError:
        raise ImageError(f"the {name} must be ASCII") from None
    if len(encoded) > TEXT_FIELD_SIZE:
        raise ImageError(f"the {name} is longer than {TEXT_FIELD_SIZE} bytes")
    return encoded.ljust(TEXT_FIELD_SIZE, b"\x00")


def bcd_date(date):
    year, month, day = date
    return int(f"{month:02d}{day:02d}{year:04d}", 16)


def fw1_end(payload):
    used = len(payload.rstrip(b"\x00"))
    return PAYLOAD_OFFSET + (used + 3) // 4 * 4


def check_version(version):
    major, minor, patch = version
    if not (0 <= major <= 0xFF and 0 <= minor <= 0xFF and 0 <= patch <= 0xFFFF):
        raise ImageError("the version must be major.minor.patch with parts up to 255, 255, 65535")


def generated_header(version, board=ECHO_MINI):
    check_version(version)
    major, minor, patch = version
    header = bytearray(OUTER_HEADER_SIZE)
    struct.pack_into("<III", header, VERSION_OFFSET, major << 24 | minor << 16, patch,
                     HEADER_MAGIC)
    struct.pack_into("<8I", header, SECTOR_FIELDS_OFFSET, *SECTOR_FIELDS)
    struct.pack_into("<I", header, FIELD_19C_OFFSET, FIELD_19C)
    struct.pack_into("<I", header, FW_SIZE_OFFSET, board.fw_size)
    return header


def build_image(firmware, brand, build_tag, date, overlay=b"", core1_mp3=b"", core1_flac=b"",
                version=DEFAULT_VERSION, glyph_faces=(), core1_aac=b"", core1_opus=b"",
                usb_overlay=b"", core1_vorbis=b"", board=ECHO_MINI):
    check_firmware(firmware)
    if board.strict:
        check_geometry(board)
    code_size, data_size = len(firmware.code), len(firmware.data)
    header = generated_header(version, board)
    struct.pack_into("<I", header, DATE_OFFSET, bcd_date(date))
    header[BRAND_OFFSET:BRAND_OFFSET + TEXT_FIELD_SIZE] = text_field(brand, "brand")
    header[BUILD_TAG_OFFSET:BUILD_TAG_OFFSET + TEXT_FIELD_SIZE] = text_field(build_tag, "build tag")
    payload = bytes(CODE_OFFSET - PAYLOAD_OFFSET) + firmware.code + firmware.data
    struct.pack_into("<I", header, FW1_END_OFFSET, fw1_end(payload))
    rows = [
        (ROW0_TARGET, CODE_BASE, code_size, ROW0_TARGET + code_size),
        (DATA_BASE, data_size, DATA_BASE + data_size, data_size + firmware.bss_size),
    ]
    if board.row2:
        rows.append(board.row2)
    rows += [(0, 0, 0, 0)] * (TABLE_CAPACITY - len(rows))
    return assemble(ImageParts(bytes(header), tuple(rows), payload, bytes(MARKER_SIZE), overlay,
                               core1_mp3, core1_flac, tuple(glyph_faces), core1_aac, core1_opus,
                               firmware.resident, usb_overlay, firmware.np_faces,
                               firmware.startup, core1_vorbis), board)


def validate_image(image):
    if len(image) < HEADER_SIZE:
        return ["the file is shorter than one header"]
    problems = []
    if image[MAGIC_OFFSET:MAGIC_OFFSET + len(MAGIC)] != MAGIC:
        problems.append("the RKnanoFW magic is missing")
    fw_size = word(image, FW_SIZE_OFFSET)
    end = fw_end(fw_size)
    if fw_size < HEADER_SIZE or fw_size % 512:
        problems.append(f"the fw size {fw_size:#x} is not a positive multiple of 512")
    if fw_size + HEADER_SIZE > len(image) or end + 4 > len(image):
        problems.append("the file is shorter than its fw size says")
        return problems
    if image[fw_size:fw_size + HEADER_SIZE] != image[:HEADER_SIZE]:
        problems.append("the header copy does not match the first 512 bytes")
    if crc32(image[:end]) != word(image, end):
        problems.append("the trailer crc does not match")
    return problems


@dataclass(frozen=True)
class Section:
    kind: int
    flags: int
    address: int
    content: bytes
    size: int


def elf_sections(elf):
    if elf[:len(ELF_IDENT)] != ELF_IDENT or len(elf) < ELF_HEADER.size:
        raise ImageError("not a 32-bit little-endian ELF file")
    fields = ELF_HEADER.unpack_from(elf)
    table, count, names_index = fields[6], fields[12], fields[13]
    raw = [ELF_SECTION.unpack_from(elf, table + index * ELF_SECTION.size)
           for index in range(count)]
    names = raw[names_index]
    sections = {}
    for name, kind, flags, address, offset, size, *_ in raw:
        start = names[4] + name
        label = elf[start:elf.index(b"\x00", start)].decode("ascii")
        content = b"" if kind == SHT_NOBITS else elf[offset:offset + size]
        sections[label] = Section(kind, flags, address, content, size)
    return sections


def check_sections(sections):
    if ".code" not in sections or ".data" not in sections:
        raise ImageError("the ELF needs .code and .data sections")
    stray = [name for name, section in sections.items()
             if section.flags & SHF_ALLOC and section.size and section.kind != SHT_NOBITS
             and name not in FIRMWARE_SECTIONS]
    if stray:
        raise ImageError("loaded sections the image would drop: " + ", ".join(sorted(stray)))
    if sections[".code"].address != CODE_BASE or sections[".data"].address != DATA_BASE:
        raise ImageError(f".code must be at {CODE_BASE:#010x} and .data at {DATA_BASE:#010x}")
    resident = sections.get(".resident")
    if resident is not None and resident.size and resident.address != RESIDENT_BASE:
        raise ImageError(f".resident must be at {RESIDENT_BASE:#010x}")
    faces = sections.get(".np_faces")
    if faces is not None and faces.size and faces.address != NP_FACES_BASE:
        raise ImageError(f".np_faces must be at {NP_FACES_BASE:#010x}")
    startup = sections.get(STARTUP_SECTION)
    if startup is not None and startup.size and startup.address != NP_FACES_BASE:
        raise ImageError(f"{STARTUP_SECTION} must share the faces window at {NP_FACES_BASE:#010x}")


def firmware_from_elf(elf):
    sections = elf_sections(elf)
    check_sections(sections)
    code, data = sections[".code"].content, sections[".data"].content
    bss = sections.get(".bss")
    if bss is not None and bss.size and bss.address != DATA_BASE + len(data):
        raise ImageError(".bss must directly follow .data")
    resident, faces = sections.get(".resident"), sections.get(".np_faces")
    startup = sections.get(STARTUP_SECTION)
    return Firmware(code=code, data=data, bss_size=bss.size if bss is not None else 0,
                    resident=resident.content if resident is not None else b"",
                    np_faces=faces.content if faces is not None else b"",
                    startup=startup.content if startup is not None else b"",
                    regions=mapping_regions(elf))


def overlay_from_elf(elf, zeroed=False):
    sections = elf_sections(elf)
    overlay = sections.get(".overlay")
    if overlay is None or overlay.address != OVERLAY_BASE:
        raise ImageError(f"the overlay ELF needs an .overlay section at {OVERLAY_BASE:#010x}")
    allowed = {".overlay", ".bss"} if zeroed else {".overlay"}
    stray = [name for name, section in sections.items()
             if section.flags & SHF_ALLOC and section.size and name not in allowed]
    if stray:
        raise ImageError("the overlay may only hold code and constants: " + ", ".join(sorted(stray)))
    bss = sections.get(".bss")
    if zeroed and bss is not None and bss.size:
        if bss.kind != SHT_NOBITS or bss.address < OVERLAY_BASE + overlay.size:
            raise ImageError("the overlay's .bss must be zeroed memory after its code")
        if bss.address + bss.size > OVERLAY_BASE + USB_OVERLAY_WINDOW:
            raise ImageError(f"the overlay and its .bss must fit {USB_OVERLAY_WINDOW:#x} bytes, "
                             "below the window the start-up code is kept in")
    return overlay.content


def elf_symbols(elf):
    """(name, binding, type, section index) for every entry of the ELF's .symtab."""
    sections = elf_sections(elf)
    symtab, strtab = sections.get(".symtab"), sections.get(".strtab")
    if symtab is None or strtab is None:
        return []
    names = strtab.content
    symbols = []
    for offset in range(0, len(symtab.content) - ELF_SYMBOL.size + 1, ELF_SYMBOL.size):
        name, _, _, info, _, index = ELF_SYMBOL.unpack_from(symtab.content, offset)
        label = names[name:names.index(b"\x00", name)].decode("ascii", "replace")
        symbols.append((label, info >> 4, info & 0xF, index))
    return symbols


def mapping_regions(elf):
    """(address, kind) of the ARM mapping symbols: "t" starts Thumb code, "d" starts data."""
    sections = elf_sections(elf)
    symtab, strtab, code = sections.get(".symtab"), sections.get(".strtab"), sections.get(".code")
    if symtab is None or strtab is None or code is None:
        return ()
    found = []
    for offset in range(0, len(symtab.content) - ELF_SYMBOL.size + 1, ELF_SYMBOL.size):
        name, value, *_ = ELF_SYMBOL.unpack_from(symtab.content, offset)
        label = strtab.content[name:strtab.content.index(b"\x00", name)]
        inside = code.address <= value < code.address + code.size
        if inside and label[:2] in (b"$t", b"$d", b"$a") and label[2:3] in (b"", b"."):
            found.append((value & ~1, chr(label[1])))
    return tuple(sorted(set(found)))


def section_symbols(elf, section):
    """Names of the symbols the ELF defines in `section`."""
    names = list(elf_sections(elf))
    if section not in names:
        return frozenset()
    wanted = names.index(section)
    return frozenset(name for name, _, _, index in elf_symbols(elf) if index == wanted and name)


def overlay_copies(main_elf, overlay_elf):
    """Functions and tables the overlay holds its own copy of although the main program has them.

    The overlay should call the main program's copy; its own would duplicate code, and for a
    module with state, the state.
    """
    main_names = {name.split(".")[0] for name, _, kind, index in elf_symbols(main_elf)
                  if kind in (STT_OBJECT, STT_FUNC) and index != SHN_UNDEF}
    return sorted(name for name, binding, kind, index in elf_symbols(overlay_elf)
                  if binding in (STB_GLOBAL, STB_WEAK) and kind in (STT_OBJECT, STT_FUNC)
                  and index not in (SHN_UNDEF, SHN_ABS) and name in main_names)


def check_overlay_copies(main_elf, overlay_elf, label):
    copies = overlay_copies(main_elf, overlay_elf)
    if copies:
        raise ImageError(f"the {label} has its own copy of what the main program has: "
                         + ", ".join(copies) + " (add them to ECHO_OVERLAY_IMPORTS)")


NM_LINE = re.compile(r"^([0-9a-f]+) (?:([0-9a-f]+) )?(\S) (\S+)(?:\t(.+):\d+)?$")


def run_nm(elf_path, nm):
    """`nm -S -l` for the ELF as (address, size, name, source file) rows."""
    try:
        result = subprocess.run([nm, "-S", "-l", str(elf_path)], capture_output=True, text=True,
                                check=False)
    except OSError as error:
        raise ImageError(f"cannot run {nm}: {error}") from None
    if result.returncode != 0:
        raise ImageError(f"{nm} failed: {result.stderr.strip()}")
    rows = []
    for line in result.stdout.splitlines():
        match = NM_LINE.match(line)
        if match:
            address, size = int(match.group(1), 16) & ~1, int(match.group(2) or "0", 16)
            rows.append((address, size, match.group(4), (match.group(5) or "").replace("\\", "/")))
    return rows


def check_np_faces_symbols(rows, startup=frozenset()):
    """Located symbols in the faces region come from src/np_faces, and src/np_faces stays in it.

    The start-up code is linked at the same addresses; `startup` names its symbols. They are
    not judged, and neither is a faces symbol at an address the start-up code also covers, since
    nm -l finds a line by address and may answer with the start-up code's. nm -l only locates
    code; a table has no line, so it can't be attributed and isn't judged.
    """
    shared = [(address, address + size) for address, size, name, _ in rows if name in startup]
    inside = [name for address, _, name, source in rows
              if in_np_faces(address) and source and NP_FACES_SOURCES not in source
              and name not in startup
              and not any(low <= address < high for low, high in shared)]
    outside = [name for address, _, name, source in rows
               if not in_np_faces(address) and NP_FACES_SOURCES in source and source.endswith(".c")]
    if inside:
        raise ImageError("symbols in the Now Playing faces region that are not from src/np_faces: "
                         + ", ".join(sorted(set(inside))))
    if outside:
        raise ImageError("src/np_faces code outside the faces region "
                         "(a function without ECHO_NP_FACES_CODE): "
                         + ", ".join(sorted(set(outside))))


def sanctioned_ranges(rows):
    """Where the loader in overlay.c may hold the faces region's address as a constant."""
    return tuple((address, address + size) for address, size, name, source in rows
                 if source.endswith(NP_FACES_SANCTIONED_SOURCE)
                 or name.split(".")[0] in NP_FACES_SANCTIONED_TABLES)


def git_output(directory, *arguments):
    result = subprocess.run(["git", "-C", str(directory), *arguments],
                            capture_output=True, text=True, check=False)
    return result.stdout.strip() if result.returncode == 0 else None


def default_build_tag(directory):
    commit = git_output(directory, "rev-parse", "--short=7", "HEAD")
    if not commit:
        return "unknown"
    dirty = git_output(directory, "status", "--porcelain", "--untracked-files=no")
    return commit[:7] + ("+" if dirty else "")


def default_date():
    today = datetime.date.today()
    return today.year, today.month, today.day


def parse_date(text):
    try:
        year, month, day = (int(part) for part in text.split("-"))
    except ValueError:
        raise argparse.ArgumentTypeError("use YYYY-MM-DD") from None
    return year, month, day


def parse_version(text):
    try:
        major, minor, patch = (int(part) for part in text.split("."))
    except ValueError:
        raise argparse.ArgumentTypeError("use major.minor.patch") from None
    return major, minor, patch


def parse_arguments(argv):
    parser = argparse.ArgumentParser(
        description="Pack a device build into an fw1 image: 5 MiB for the Echo Mini, "
                    "13 MiB for the Neo")
    parser.add_argument("--board", choices=sorted(BOARDS), default=ECHO_MINI.name,
                        help="the player the image is for (default echo-mini)")
    parser.add_argument("--card-output", type=Path,
                        help="Neo only: card root to write .echo/neo_image.bin into")
    parser.add_argument("--version", type=parse_version, default=DEFAULT_VERSION,
                        help="major.minor.patch written to the header")
    parser.add_argument("--elf", type=Path, required=True,
                        help="device ELF with .code at 0x03050000 and .data at 0x03004000")
    parser.add_argument("--nm", default="arm-none-eabi-nm",
                        help="the nm that attributes the faces region's symbols to sources")
    parser.add_argument("--brand", default="EchoPod")
    parser.add_argument("--build-tag", help="defaults to the short git commit, + when dirty")
    parser.add_argument("--date", type=parse_date, help="YYYY-MM-DD; defaults to today")
    parser.add_argument("--overlay", type=Path, help="rescan overlay ELF linked at 0x0307A000")
    parser.add_argument("--usb-overlay", type=Path,
                        help="USB and update overlay ELF linked at 0x0307A000")
    parser.add_argument("--core1-mp3", type=Path, help="core 1 MP3 program, a raw binary")
    parser.add_argument("--core1-flac", type=Path, help="core 1 FLAC program, a raw binary")
    parser.add_argument("--core1-aac", type=Path, help="core 1 AAC program, a raw binary")
    parser.add_argument("--core1-opus", type=Path, help="core 1 Opus program, a raw binary")
    parser.add_argument("--core1-vorbis", type=Path, help="core 1 Vorbis program, a raw binary")
    parser.add_argument("--glyph-face", type=Path, action="append", default=[],
                        help="glyph pack face, in face order; a missing file is an empty face")
    parser.add_argument("--output", type=Path, required=True)
    arguments = parser.parse_args(argv)
    if arguments.card_output is not None and not BOARDS[arguments.board].card_name:
        parser.error(f"--card-output has nothing to write for --board {arguments.board}")
    return arguments


def manifest_name(path, folder):
    try:
        return Path(os.path.relpath(path, folder)).as_posix()
    except ValueError:
        return path.resolve().as_posix()


def write_outputs(image, output, board, card_output=None):
    """Write the image and the board's companion files; returns every path written.

    The slot and card files are the image without its CRC trailer, the bytes a slot holds.
    """
    slot = image[:fw_end(board.fw_size)]
    files = {output: image}
    for name in board.copies:
        files.setdefault(output.with_name(name), image)
    if board.slot_name:
        files.setdefault(output.with_name(board.slot_name), slot)
    if card_output is not None and board.card_name:
        files.setdefault(card_output / board.card_name, slot)
    for path, content in files.items():
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(content)
    written = list(files)
    if board.sums_name:
        lines = [f"{hashlib.sha256(content).hexdigest()}  {manifest_name(path, output.parent)}\n"
                 for path, content in files.items()]
        sums = output.with_name(board.sums_name)
        sums.write_bytes("".join(lines).encode("utf-8"))
        written.append(sums)
    return written


def with_symbol_checks(firmware, elf_path, nm, startup=frozenset()):
    if not firmware.np_faces and not firmware.startup:
        return firmware
    rows = run_nm(elf_path, nm)
    check_np_faces_symbols(rows, startup)
    return replace(firmware, sanctioned=sanctioned_ranges(rows))


def main(argv=None):
    arguments = parse_arguments(argv)
    board = BOARDS[arguments.board]
    build_tag = arguments.build_tag or default_build_tag(Path(__file__).resolve().parents[1])
    date = arguments.date or default_date()
    try:
        main_elf = arguments.elf.read_bytes()
        firmware = with_symbol_checks(firmware_from_elf(main_elf), arguments.elf, arguments.nm,
                                      section_symbols(main_elf, STARTUP_SECTION))
        overlay = usb_overlay = b""
        if arguments.overlay:
            overlay_elf = arguments.overlay.read_bytes()
            check_overlay_copies(main_elf, overlay_elf, "rescan overlay")
            overlay = overlay_from_elf(overlay_elf)
        if arguments.usb_overlay:
            usb_overlay_elf = arguments.usb_overlay.read_bytes()
            check_overlay_copies(main_elf, usb_overlay_elf, "USB overlay")
            usb_overlay = overlay_from_elf(usb_overlay_elf, zeroed=True)
        core1_mp3 = arguments.core1_mp3.read_bytes() if arguments.core1_mp3 else b""
        core1_flac = arguments.core1_flac.read_bytes() if arguments.core1_flac else b""
        core1_aac = arguments.core1_aac.read_bytes() if arguments.core1_aac else b""
        core1_opus = arguments.core1_opus.read_bytes() if arguments.core1_opus else b""
        core1_vorbis = arguments.core1_vorbis.read_bytes() if arguments.core1_vorbis else b""
        glyph_faces = [path.read_bytes() if path.exists() else b""
                       for path in arguments.glyph_face]
        image = build_image(firmware, arguments.brand, build_tag, date, overlay, core1_mp3,
                            core1_flac, arguments.version, glyph_faces, core1_aac, core1_opus,
                            usb_overlay, core1_vorbis, board)
    except ImageError as error:
        print(f"error: {error}", file=sys.stderr)
        return 1
    problems = validate_image(image)
    if problems:
        print("error: " + "; ".join(problems), file=sys.stderr)
        return 1
    written = write_outputs(image, arguments.output, board, arguments.card_output)
    print(f"wrote {arguments.output} ({board.name}, {build_tag}): "
          f"code {len(firmware.code):,} bytes, "
          f"overlay {len(overlay):,} bytes, resident {len(firmware.resident):,} bytes, "
          f"np_faces {len(firmware.np_faces):,} bytes, "
          f"start-up {len(firmware.startup):,} bytes, "
          f"USB overlay {len(usb_overlay):,} bytes, "
          f"core 1 MP3 {len(core1_mp3):,} bytes, "
          f"core 1 FLAC {len(core1_flac):,} bytes, core 1 AAC {len(core1_aac):,} bytes, core 1 Opus {len(core1_opus):,} bytes, core 1 Vorbis {len(core1_vorbis):,} bytes, "
          f"glyph faces {sum(len(face) for face in glyph_faces):,} bytes, "
          f".data {len(firmware.data)} bytes, .bss {firmware.bss_size:,} bytes, "
          f"crc {word(image, fw_end(board.fw_size)):#010x}")
    for extra in written[1:]:
        print(f"wrote {extra}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
