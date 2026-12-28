"""Change the middle circle's radius while paused in the debugger."""
import s3lcd
import time
colors = [s3lcd.RED, s3lcd.GREEN, s3lcd.BLUE]


def draw(tft):
    """Draw three circles and report their radii to the Debug Console."""
    sizes = bytearray([20, 30, 20])
    radius = preview(tft, sizes)
    sizes[1] = radius  # BREAKPOINT: set radius = 45 before this line runs
    render(tft, sizes)
    print("Circle radii:", list(sizes))
    for _ in range(100):
        tft.show()
        time.sleep_ms(40)


def preview(tft, sizes):
    """Present the starting image before the breakpoint and return the middle radius."""
    render(tft, sizes)
    tft.show()
    return sizes[1]


def render(tft, sizes):
    """Draw the circles in the framebuffer."""
    tft.fill(s3lcd.BLACK)
    for i in range(3):
        tft.fill_circle(60 + 100 * i, 90, sizes[i], colors[i])


screen = s3lcd.Display(320, 180, title="S3LCD debugger test")
screen.init()
try:
    draw(screen)
finally:
    screen.deinit()
