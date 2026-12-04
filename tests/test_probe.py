#!/usr/bin/env python3
"""Runs cgmb_probe against a fake DivingStation and checks the converted hand pose."""
import json
import math
import socket
import struct
import subprocess
import sys
import threading
import time

PROTOCOL_VERSION = 2
PROFILE_NAME = 'Capture "profile" / 棒\nNext'
WRONG_UUID = "3f8b6a52-3c1d-4e0a-9b7e-5d2c1a4f6e01"
PROFILE_UUID = "0f8b6a52-3c1d-4e0a-9b7e-5d2c1a4f6e01"
PARENTS = [-1, 0, 1, 2, 3, 0, 5, 6, 7, 8, 0, 10, 11, 12, 13, 0, 15, 16, 17, 18, 0, 20, 21, 22, 23]
ROTATION_NODES = [1, 2, 3, 5, 6, 7, 8, 10, 11, 12, 13, 15, 16, 17, 18, 20, 21, 22, 23]
GLOVES = {"Left": ("CG3-TEST-L", True), "Right": ("CG3-TEST-R", False)}


def osc_string(value):
    raw = value.encode("utf-8") + b"\0"
    return raw + b"\0" * ((4 - len(raw) % 4) % 4)


def osc_message(address, args):
    tags = ","
    payload = b""
    for kind, value in args:
        tags += kind
        if kind == "i":
            payload += struct.pack(">i", value)
        elif kind == "f":
            payload += struct.pack(">f", value)
        else:
            payload += osc_string(value)
    return osc_string(address) + osc_string(tags) + payload


def to_i32(value):
    value &= 0xFFFFFFFF
    return value - (1 << 32) if value >= (1 << 31) else value


def device_message():
    args = [("i", PROTOCOL_VERSION)]
    for name, (glove_id, is_left) in GLOVES.items():
        args += [("s", glove_id), ("s", ""), ("i", 80), ("i", 1), ("i", int(is_left)),
                 ("i", 3), ("i", 4 if is_left else 6), ("i", 1), ("s", f"ContactGlove3 {name}"),
                 ("i", 0)]
    return osc_message("/DS2/HC/Device", args)


def axis_angle(axis, degrees):
    n = math.sqrt(sum(a * a for a in axis))
    s = math.sin(math.radians(degrees) / 2) / n
    return (math.cos(math.radians(degrees) / 2), axis[0] * s, axis[1] * s, axis[2] * s)


def skeleton_frame(is_left, raw):
    z = -1.0 if is_left else 1.0
    positions = [(0.0, 0.0, 0.0)]
    for finger in range(5):
        base_z = (0.025 - 0.011 * finger) * z
        count = 4 if finger == 0 else 5
        for joint in range(count):
            positions.append((-0.02 - (0.05 if raw else 0.03) * joint, 0.004 * joint, base_z))
    rotations = {}
    for i, node in enumerate(ROTATION_NODES):
        rotations[node] = axis_angle((0.3 * (i % 3), 1.0, 0.2 * i), 5.0 + 3.0 * i)
    return positions, rotations


def skeleton_message(glove_id, is_left, generated_at, raw):
    positions, rotations = skeleton_frame(is_left, raw)
    args = [("i", PROTOCOL_VERSION), ("s", glove_id)]
    if not raw:
        args.append(("s", PROFILE_UUID))
    args += [("i", int(is_left)),
            ("i", to_i32(generated_at >> 32)), ("i", to_i32(generated_at)), ("i", 0)]
    for p in positions:
        args += [("f", c) for c in p]
    for node in ROTATION_NODES:
        args += [("f", c) for c in rotations[node]]
    return osc_message("/DS2/HC/HandSkeletonRaw" if raw else "/DS2/HC/HandSkeleton", args)


def q_mul(a, b):
    aw, ax, ay, az = a
    bw, bx, by, bz = b
    return (aw * bw - ax * bx - ay * by - az * bz,
            aw * bx + ax * bw + ay * bz - az * by,
            aw * by - ax * bz + ay * bw + az * bx,
            aw * bz + ax * by - ay * bx + az * bw)


def q_rotate(q, v):
    w, x, y, z = q
    r = q_mul(q_mul(q, (0.0, *v)), (w, -x, -y, -z))
    return r[1:]


def expected_pose(is_left, raw):
    positions, rotations = skeleton_frame(is_left, raw)
    f32 = lambda value: struct.unpack(">f", struct.pack(">f", value))[0]
    positions = [tuple(f32(c) for c in p) for p in positions]
    rotations = {k: tuple(f32(c) for c in q) for k, q in rotations.items()}
    glob = [(1.0, 0.0, 0.0, 0.0)] * 25
    translations = [[c * 100.0 for c in positions[0]]]
    for node in range(1, 25):
        parent = PARENTS[node]
        local = rotations.get(node, (1.0, 0.0, 0.0, 0.0))
        n = math.sqrt(sum(c * c for c in local))
        local = tuple(c / n for c in local)
        glob[node] = q_mul(glob[parent], local)
        pw, px, py, pz = glob[parent]
        offset = [positions[node][i] - positions[parent][i] for i in range(3)]
        translations.append([c * 100.0 for c in q_rotate((pw, -px, -py, -pz), offset)])
    return translations


def free_udp_port():
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sock:
        sock.bind(("127.0.0.1", 0))
        return sock.getsockname()[1]


def check_mode(probe, raw):
    ds_socket = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    ds_socket.bind(("127.0.0.1", 0))
    ds_socket.settimeout(0.2)
    ds_port = ds_socket.getsockname()[1]
    receive_port = free_udp_port()

    received = []
    stop = threading.Event()

    def listen():
        while not stop.is_set():
            try:
                data, _ = ds_socket.recvfrom(65536)
                received.append(data)
                if data.startswith(osc_string("/DS2/HC/HandSkeleton/Profile/Get")) and PROFILE_UUID.encode() in data:
                    header = osc_string("/DS2/HC/HandSkeleton/Profile/Get") + osc_string(",iis")
                    _, request_id = struct.unpack_from(">ii", data, len(header))
                    def reply(identifier, uuid, name):
                        return osc_message("/DS2/HC/HandSkeleton/Profile",
                            [("i", PROTOCOL_VERSION), ("i", identifier), ("s", uuid),
                             ("i", 0), ("s", name), ("s", "Description")])
                    ds_socket.sendto(reply(request_id + 1, PROFILE_UUID, "Unmatched ID"),
                                     ("127.0.0.1", receive_port))
                    ds_socket.sendto(reply(request_id, WRONG_UUID, "Unmatched UUID"),
                                     ("127.0.0.1", receive_port))
                    time.sleep(0.05)
                    ds_socket.sendto(reply(request_id, PROFILE_UUID, PROFILE_NAME),
                                     ("127.0.0.1", receive_port))
            except socket.timeout:
                pass

    def send():
        sender = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        while not stop.is_set():
            now = int(time.time() * 1000)
            sender.sendto(device_message(), ("127.0.0.1", receive_port))
            for glove_id, is_left in GLOVES.values():
                for raw_packet in (False, True):
                    sender.sendto(skeleton_message(glove_id, is_left, now, raw_packet),
                                  ("127.0.0.1", receive_port))
            time.sleep(0.02)
        sender.close()

    threads = [threading.Thread(target=listen, daemon=True), threading.Thread(target=send, daemon=True)]
    for thread in threads:
        thread.start()

    try:
        args = [probe, "--port", str(ds_port), "--receive-port", str(receive_port)]
        args += ["--raw", "--duration", "10", "--until-tracking"] if raw else ["--duration", "2", "--print-pose"]
        result = subprocess.run(args, capture_output=True, encoding="utf-8", timeout=15)
    finally:
        stop.set()
        for thread in threads:
            thread.join(timeout=2)
        ds_socket.close()

    if result.returncode != 0:
        print(result.stdout, result.stderr, sep="\n", file=sys.stderr)
        print(f"cgmb_probe exited with {result.returncode}", file=sys.stderr)
        return 1

    latest = {}
    for line in result.stdout.splitlines():
        record = json.loads(line)
        if record["profileName"] not in ("", PROFILE_NAME):
            print(f"Probe displayed an uncorrelated profile response: {record['profileName']!r}", file=sys.stderr)
            return 1
        latest[record["side"]] = record

    failures = []
    for side, (glove_id, is_left) in GLOVES.items():
        record = latest.get(side)
        if not record or record["status"] != "Tracking" or record["glove"] != glove_id:
            failures.append(f"{side}: unexpected record {record and {k: record[k] for k in ('status', 'glove')}}")
            continue
        if record["profileUuid"] != ("" if raw else PROFILE_UUID) or record["profileName"] != ("" if raw else PROFILE_NAME):
            failures.append(f"{side}: unexpected profile metadata")
        for node, (actual, expected) in enumerate(zip(record["t"], expected_pose(is_left, raw))):
            if any(abs(a - e) > 1e-3 for a, e in zip(actual, expected)):
                failures.append(f"{side} node {node}: {actual} != {expected}")

    if not any(b"/DS2/HC/Connect" in packet for packet in received):
        failures.append("fake DivingStation did not receive /DS2/HC/Connect")

    requests = sum(packet.startswith(osc_string("/DS2/HC/HandSkeleton/Profile/Get"))
                   for packet in received)
    if requests != (0 if raw else 1):
        failures.append(f"expected {'zero' if raw else 'one shared'} profile request, got {requests}")

    for failure in failures:
        print(failure, file=sys.stderr)
    if not failures:
        print("cgmb_probe converted both hands as expected")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(check_mode(sys.argv[1], raw=False) or check_mode(sys.argv[1], raw=True))
