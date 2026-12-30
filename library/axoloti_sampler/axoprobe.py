#!/usr/bin/env python3
"""Query an Axoloti Core for its firmware version over the vendor bulk interface."""
import time, usb.core, usb.util

dev = usb.core.find(idVendor=0x16C0, idProduct=0x0442)
if dev is None:
    raise SystemExit("Axoloti Core not found")
print("Product :", usb.util.get_string(dev, dev.iProduct))
print("bcdDev  : %x.%02x" % (dev.bcdDevice >> 8, dev.bcdDevice & 0xFF))

cfg = dev.get_active_configuration()
intf = next(i for i in cfg if i.bInterfaceClass == 0xFF)
usb.util.claim_interface(dev, intf.bInterfaceNumber)
try:
    dev.write(0x02, b"AxoV", timeout=1000)
    buf, deadline = bytearray(), time.time() + 3
    while time.time() < deadline:
        try:
            buf += bytes(dev.read(0x82, 4096, timeout=200))
        except usb.core.USBTimeoutError:
            pass
        i = buf.find(b"AxoV")
        if i >= 0 and len(buf) >= i + 16:
            d = buf[i + 4:i + 16]
            print("Firmware: %d.%d.%d.%d" % tuple(d[0:4]))
            print("FW CRC  : 0x%08X" % int.from_bytes(d[4:8], "little"))
            print("Entry   : 0x%08X" % int.from_bytes(d[8:12], "little"))
            break
    else:
        print("No version reply. Raw data received:", bytes(buf[:200]))
finally:
    usb.util.release_interface(dev, intf.bInterfaceNumber)
