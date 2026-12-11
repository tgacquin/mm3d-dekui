"""Remove the Clock Tower hint stone and its shots from the player's scene files."""
import struct


SCENE = 'z2_insidetower_info.zsi'
ROOM = 'z2_insidetower_0_info.zsi'
CUE_SIZES = {10: 12, 113: 48, 130: 48, 150: 8, 151: 8, 152: 8,
             156: 12, 200: 48, 201: 48, 300: 8}


def unpack_scene(data):
    if data[:4] != b'LzS\x01':
        raise ValueError('Unexpected Clock Tower scene compression')
    size, packed = struct.unpack_from('<II', data, 8)
    if packed != len(data) - 16 or size != 0xc39c:
        raise ValueError('Unexpected Clock Tower scene size')
    window = bytearray(4096)
    head = 0xfee
    stream = iter(data[16:])
    output = bytearray()
    while len(output) < size:
        flags = next(stream)
        for bit in range(8):
            if len(output) == size:
                break
            first = next(stream)
            if flags & (1 << bit):
                window[head] = first
                output.append(first)
                head = (head + 1) & 4095
            else:
                second = next(stream)
                offset = first | ((second & 0xf0) << 4)
                for i in range((second & 15) + 3):
                    value = window[(offset + i) & 4095]
                    output.append(value)
                    window[head] = value
                    head = (head + 1) & 4095
    return output


def cut_camera(data, start, stop):
    camera = bytearray()
    pos = frame = 0
    removed = []
    while pos < len(data) - 4:
        points, _, _, duration = struct.unpack_from('<4H', data, pos)
        end = pos + 8 + points * 36
        if start <= frame < stop:
            removed.append(duration)
        else:
            camera.extend(data[pos:end])
        pos = end
        frame += duration
    if data[pos:] != b'\xff' * 4 or removed != [40, 50, 90]:
        raise ValueError('Unexpected Clock Tower camera track')
    return camera + data[pos:]


def cut_script(data, name, start):
    count, duration, camera_type, size = struct.unpack_from('<4I', data, 48)
    if data[:4] != b'\0BDJ' or data[12:44].rstrip(b'\0') != name or camera_type != 90:
        raise ValueError('Unexpected Clock Tower cutscene')
    length = 180
    stop = start + length
    camera = cut_camera(data[64:64 + size], start, stop)
    result = bytearray(data[:64])
    struct.pack_into('<I', result, 52, duration - length)
    struct.pack_into('<I', result, 60, len(camera))
    result.extend(camera)
    pos = 64 + size
    removed_messages = []
    for _ in range(count - 1):
        cue, rows = struct.unpack_from('<II', data, pos)
        pos += 8
        width = CUE_SIZES[cue]
        # The salesman's gesture cues start one frame before the camera cuts.
        cut = start - 1 if cue == 130 else start
        kept = []
        for _ in range(rows):
            row = bytearray(data[pos:pos + width])
            pos += width
            kind, begin, end = struct.unpack_from('<3H', row)
            if cut <= begin < cut + length and end <= cut + length:
                if cue == 10 and kind != 0xffff:
                    removed_messages.append(kind)
                continue
            begin -= min(length, max(0, begin - cut))
            end -= min(length, max(0, end - cut))
            struct.pack_into('<HH', row, 2, begin, end)
            # Join the two blank text spans on either side of the removed shots.
            if cue == 10 and kind == 0xffff and kept and kept[-1][:2] == row[:2] and (
                    kept[-1][4:6] == row[2:4] and kept[-1][6:] == row[6:]):
                kept[-1][4:6] = row[4:6]
            else:
                kept.append(row)
        result.extend(struct.pack('<II', cue, len(kept)))
        result.extend(b''.join(kept))
    if pos != len(data) or removed_messages != [0x2054, 0x204f]:
        raise ValueError('Unexpected Clock Tower dialogue sequence')
    # The scene indexes each embedded script by offset. Keep its allocation intact.
    return result.ljust(len(data), b'\0')


def remove_intro(source):
    scene = unpack_scene(source)
    for name, offset, end, start in (
            (b'meetmask_start.jdb', 0x4dd0, 0x613c, 810),
            (b'meetmask_again.jdb', 0x9edc, 0xac2c, 600)):
        scene[offset:end] = cut_script(scene[offset:end], name, start)
    return bytes(scene)


def remove_stone(source):
    room = bytearray(source)
    cmd, count, _, offset = struct.unpack_from('<BBHI', room, 0x40)
    if cmd != 1 or count != 15:
        raise ValueError('Unexpected Clock Tower actor list')
    actors = 16 + offset
    end = actors + count * 16
    stone = actors + 12 * 16
    if struct.unpack_from('<H3h', room, stone) != (0x241, 254, -30, 42):
        raise ValueError('Expected Clock Tower stone spawn')
    room[stone:end] = room[stone + 16:end] + bytes(16)
    room[0x41] = count - 1
    return bytes(room)
