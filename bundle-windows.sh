#!/bin/bash
# Makes the folder HPMS-Windows/ that runs on ANY Windows PC (no MSYS2 needed).
# Run it in the "MSYS2 UCRT64" terminal AFTER ./build-windows.sh
set -e
OUT=HPMS-Windows
rm -rf "$OUT"
mkdir -p "$OUT/lib" "$OUT/share/icons" "$OUT/share/glib-2.0"

# 1. The program
cp hpms.exe "$OUT/"

# 2. Every DLL hpms.exe needs (ldd lists them; keep the ones from /ucrt64)
ldd hpms.exe | grep -i '/ucrt64/' | awk '{print $3}' | xargs -I{} cp -n {} "$OUT/"

# 3. Image loaders (PNG + SVG; SVG draws the tick inside the checkboxes)
cp -r /ucrt64/lib/gdk-pixbuf-2.0 "$OUT/lib/"
for f in "$OUT"/lib/gdk-pixbuf-2.0/2.10.0/loaders/*.dll; do
    ldd "$f" | grep -i '/ucrt64/' | awk '{print $3}' | xargs -I{} cp -n {} "$OUT/"
done

# 4. Icons and GTK settings
cp -r /ucrt64/share/icons/Adwaita /ucrt64/share/icons/hicolor "$OUT/share/icons/"
cp -r /ucrt64/share/glib-2.0/schemas "$OUT/share/glib-2.0/"
glib-compile-schemas "$OUT/share/glib-2.0/schemas"

echo "Done: $OUT/ is ready. Double-click $OUT/hpms.exe to test."
