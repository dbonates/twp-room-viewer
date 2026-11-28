#!/bin/sh
# Regenerates RoomViewer.icns from RoomViewer.svg. Requires macOS and ImageMagick.
# Quick Look renders the SVG on white, so the rounded tile is cut out again here.
set -eu
cd "$(dirname "$0")"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
qlmanage -t -s 1024 -o "$work" RoomViewer.svg >/dev/null 2>&1
magick -size 1024x1024 xc:black -fill white \
  -draw 'roundrectangle 101,101 922,922 183,183' "$work/mask.png"
magick "$work/RoomViewer.svg.png" "$work/mask.png" -alpha off \
  -compose CopyOpacity -composite "$work/icon.png"
set=$work/RoomViewer.iconset
mkdir "$set"
for size in 16 32 128 256 512; do
  magick "$work/icon.png" -resize "${size}x${size}" "$set/icon_${size}x${size}.png"
  double=$((size * 2))
  magick "$work/icon.png" -resize "${double}x${double}" "$set/icon_${size}x${size}@2x.png"
done
iconutil -c icns -o RoomViewer.icns "$set"
