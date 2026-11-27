#!/bin/bash
# Fabrique l'installateur macOS (.pkg) : VST3 + AU + application autonome.
# Usage : installer/mac/build_pkg.sh <dossier Release des artefacts> <version> <dossier de sortie>
set -euo pipefail

SRC="$1"
VERSION="$2"
OUT="$3"
NAME="Ondes"
ID="com.strangelove.ondes"
HERE="$(cd "$(dirname "$0")" && pwd)"
WORK="$(mktemp -d)"

mkdir -p "$OUT"

# Signature ad hoc (pas de compte développeur Apple) : nécessaire pour les Mac Apple Silicon
for b in "$SRC/VST3/$NAME.vst3" "$SRC/AU/$NAME.component" "$SRC/Standalone/$NAME.app"; do
  codesign --force --deep --sign - "$b"
done

make_component () {   # $1 = bundle, $2 = suffixe d'identifiant, $3 = dossier d'installation
  local bundle="$1" suffix="$2" dest="$3"
  local root="$WORK/root-$suffix"
  mkdir -p "$root"
  cp -R "$bundle" "$root/"
  pkgbuild --analyze --root "$root" "$WORK/$suffix.plist"
  # empêche l'installateur de « déplacer » l'install vers une ancienne copie trouvée ailleurs
  python3 - "$WORK/$suffix.plist" <<'PY'
import plistlib, sys
p = sys.argv[1]
with open(p, 'rb') as f: items = plistlib.load(f)
for it in items: it['BundleIsRelocatable'] = False
with open(p, 'wb') as f: plistlib.dump(items, f)
print(f"{len(items)} bundle(s) non relocalisable(s)")
PY
  pkgbuild --root "$root" \
           --component-plist "$WORK/$suffix.plist" \
           --identifier "$ID.$suffix" \
           --version "$VERSION" \
           --install-location "$dest" \
           "$WORK/$suffix.pkg"
}

make_component "$SRC/VST3/$NAME.vst3"       vst3       "/Library/Audio/Plug-Ins/VST3"
make_component "$SRC/AU/$NAME.component"    au         "/Library/Audio/Plug-Ins/Components"
make_component "$SRC/Standalone/$NAME.app"  standalone "/Applications"

sed "s/__VERSION__/$VERSION/g" "$HERE/distribution.xml" > "$WORK/distribution.xml"

productbuild --distribution "$WORK/distribution.xml" \
             --package-path "$WORK" \
             --resources "$HERE/resources" \
             "$OUT/Ondes-$VERSION-macOS.pkg"

echo "Installateur créé : $OUT/Ondes-$VERSION-macOS.pkg"
