"""Создаёт USB_RECOVERY.zip из файлов прошивки для Flash Download Tool."""
import pathlib
import zipfile

ROOT = pathlib.Path(".")
src = ROOT / "usb_recovery" / "USB_RECOVERY"
dst = ROOT / "release" / "USB_RECOVERY.zip"
dst.parent.mkdir(parents=True, exist_ok=True)

with zipfile.ZipFile(dst, "w", zipfile.ZIP_DEFLATED) as z:
    for f in sorted(src.iterdir()):
        z.write(f, "USB_RECOVERY/" + f.name)

print(f"USB_RECOVERY.zip: {dst} ({dst.stat().st_size} bytes)")
