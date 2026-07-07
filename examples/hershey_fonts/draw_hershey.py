import s3lcd
import tft_config

import scripts as font

tft = tft_config.config(tft_config.WIDE)

def draw_hershey(hershey, s, x, y, color=(255,255,255), scale=1.0):
    # normalize input string/char code
    if isinstance(s, int):
        s = chr(s)
    s = str(s)

    # get buffers (accept module-like or dict-like)
    try:
        index = hershey['INDEX']
        font = hershey['FONT']
    except Exception:
        index = getattr(hershey, 'INDEX')
        font = getattr(hershey, 'FONT')

    # helpers for byte access & signed conversion
    def bget(buf, i):
        v = buf[i]
        return v - 256 if v > 127 else v

    def uget(buf, i):
        v = buf[i]
        return v if v >= 0 else v + 256

    pos_x = x
    pos_y = y
    penup = True

    for ch in s:
        c = ord(ch)
        if 32 <= c <= 127:
            ii = (c - 32) * 2
            offset = uget(index, ii) | (uget(index, ii + 1) << 8)

            length = uget(font, offset); offset += 1
            left = int(scale * (bget(font, offset) - 0x52) + 0.5); offset += 1
            right = int(scale * (bget(font, offset) - 0x52) + 0.5); offset += 1
            width = right - left

            if length:
                from_x = from_y = None
                for i in range(length):
                    if uget(font, offset) == ord(' '):
                        offset += 2
                        penup = True
                        continue

                    vx = int(scale * (bget(font, offset) - 0x52) + 0.5); offset += 1
                    vy = int(scale * (bget(font, offset) - 0x52) + 0.5); offset += 1

                    if i == 0 or penup:
                        from_x = pos_x + vx - left
                        from_y = pos_y + vy
                    else:
                        to_x = pos_x + vx - left
                        to_y = pos_y + vy
                        line(from_x, from_y, to_x, to_y, color)
                        from_x, from_y = to_x, to_y

                    penup = False

            pos_x += width


def main():
    tft.init()
    tft.fill(0)
    draw_hershey(font, "Hello", 10, 30, (255,255,255), 1.0)


main()