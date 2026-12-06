#!/usr/bin/env bash
# Assemble le site GitHub Pages dans _site/ : pages Markdown + guide de test + page de flash (caméra et centrale).
# Prérequis : firmwares compilés (pio run dans firmware/cam et firmware/central), npm et le paquet Python « markdown ».
set -euo pipefail
cd "$(dirname "$0")/.."
core="${PLATFORMIO_CORE_DIR:-$HOME/.platformio}"

# Pages Markdown (README et docs/), guide de test et page de flash : voir tools/site/build.py
python3 tools/site/build.py _site

boot_app0="$(find "$core/packages" -path '*/tools/partitions/boot_app0.bin' | head -n1)"
[ -n "$boot_app0" ] || { echo "boot_app0.bin introuvable" >&2; exit 1; }
tmp="$(mktemp -d)"
npm install --prefix "$tmp" --no-save --ignore-scripts esp-web-tools@10.5.2 >/dev/null
cp -r "$tmp/node_modules/esp-web-tools/dist/web" _site/flash/esp-web-tools
cp "$tmp/node_modules/esp-web-tools/LICENSE" _site/flash/esp-web-tools/LICENSE 2>/dev/null || true
rm -rf "${tmp:?}"

# Arguments : dossier du firmware, environnement PlatformIO, dossier du site, nom, famille de puce, adresse du bootloader.
# Parties séparées : une mise à jour sans effacement conserve la NVS (Wi-Fi enregistré).
flash() {
  local dir="$1" env="$2" out="_site/flash/$3" build="$1/.pio/build/$2"
  local version
  version="$(grep -o 'BF_FW_VERSION="[^"]*"' "$dir/platformio.ini" | head -n1 | cut -d'"' -f2)"
  [ -n "$version" ] || { echo "version de $dir introuvable" >&2; exit 1; }
  mkdir -p "$out"
  cp "$build/bootloader.bin" "$build/partitions.bin" "$build/firmware.bin" "$out/"
  cp "$boot_app0" "$out/boot_app0.bin"
  # « ota » : lu par le module qui se met à jour seul depuis le site (taille et md5 vérifiés).
  local md5 size
  md5="$(md5sum "$out/firmware.bin" | cut -d' ' -f1)"
  size="$(stat -c %s "$out/firmware.bin")"
  cat > "$out/manifest.json" <<JSON
{
  "name": "$4",
  "version": "$version",
  "ota": { "path": "firmware.bin", "md5": "$md5", "size": $size },
  "new_install_prompt_erase": true,
  "builds": [{
    "chipFamily": "$5",
    "parts": [
      { "path": "bootloader.bin", "offset": $6 },
      { "path": "partitions.bin", "offset": 32768 },
      { "path": "boot_app0.bin", "offset": 57344 },
      { "path": "firmware.bin", "offset": 65536 }
    ]
  }]
}
JSON
  echo "$4 : version $version"
}
# ESP32 (caméra) : bootloader à 0x1000 ; ESP32-S3 (centrale) : à 0x0.
flash firmware/cam esp32cam cam "BigFarm - caméra ESP32-CAM" ESP32 4096
flash firmware/central guition-4848s040 central "BigFarm - centrale Guition 4848S040" ESP32-S3 0
echo "Site prêt dans _site/"
