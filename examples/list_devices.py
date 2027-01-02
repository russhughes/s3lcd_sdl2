"""List compiled virtual displays without opening a window."""

import s3lcd

for device in s3lcd.devices():
    name, width, height = s3lcd.device_info(device)
    print("%s  %dx%d" % (name, width, height))
