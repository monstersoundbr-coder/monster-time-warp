#!/bin/bash
# =============================================================================
#  MONSTER TIME WARP - Monster Sound BR
#  Compila VST3 + AU + programa (Apple Silicon e Intel) e gera o instalador .pkg
# =============================================================================
cd "$(dirname "$0")" || exit 1
DIR="$(pwd)"; VERSAO="1.0.1"; JUCE_TAG="9.0.7"; CM_VER="3.31.6"
NOME="Monster Time Warp"; ART="$DIR/build/MonsterTimeWarp_artefacts/Release"; SAIDA="$DIR/Instalador"

erro() { echo; echo "===== DEU ERRO: $1"; echo "Tire foto da tela e mande no chat."; exit 1; }

echo "=== MONSTER TIME WARP: compilando para Mac ==="
[ "$(uname)" = "Darwin" ] || erro "este arquivo so roda em Mac."
if ! xcode-select -p >/dev/null 2>&1; then
    xcode-select --install
    erro "faltam as ferramentas da Apple. Clique em Instalar na janela que abriu, espere terminar e rode de novo."
fi

# ---------- CMake ----------
CMAKE=""
for c in "$(command -v cmake)" /opt/homebrew/bin/cmake /usr/local/bin/cmake /Applications/CMake.app/Contents/bin/cmake "$DIR/.ferramentas/cmake-$CM_VER-macos-universal/CMake.app/Contents/bin/cmake"; do
    if [ -n "$c" ] && [ -x "$c" ]; then CMAKE="$c"; break; fi
done
if [ -z "$CMAKE" ]; then
    echo "Baixando o CMake (so na primeira vez)..."
    mkdir -p "$DIR/.ferramentas"
    curl -fL "https://github.com/Kitware/CMake/releases/download/v$CM_VER/cmake-$CM_VER-macos-universal.tar.gz" | tar xz -C "$DIR/.ferramentas" || erro "nao consegui baixar o CMake."
    CMAKE="$DIR/.ferramentas/cmake-$CM_VER-macos-universal/CMake.app/Contents/bin/cmake"
fi
echo "CMake: $CMAKE"

# ---------- JUCE ----------
JUCE=""
for j in "$DIR/JUCE" "$HOME/JUCE" "$HOME/Desktop/JUCE" "$HOME/Downloads/JUCE" "$HOME/Documents/JUCE" "/Applications/JUCE"; do
    if [ -f "$j/CMakeLists.txt" ] && [ -f "$j/modules/juce_core/juce_core.h" ]; then JUCE="$j"; break; fi
done
if [ -z "$JUCE" ]; then
    echo "Baixando o JUCE $JUCE_TAG (so na primeira vez)..."
    git clone --depth 1 --branch "$JUCE_TAG" https://github.com/juce-framework/JUCE.git "$DIR/JUCE" || erro "nao consegui baixar o JUCE."
    JUCE="$DIR/JUCE"
fi
echo "JUCE:  $JUCE"

# ---------- compila ----------
echo; echo "=== 1/3 Gerando o projeto ==="
rm -f "$DIR/build/CMakeCache.txt"
"$CMAKE" -S "$DIR" -B "$DIR/build" -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Release -DJUCE_DIR="$JUCE" || erro "falha ao gerar o projeto."
echo; echo "=== 2/3 Compilando (demora alguns minutos) ==="
"$CMAKE" --build "$DIR/build" --target MonsterTimeWarp_VST3 MonsterTimeWarp_AU MonsterTimeWarp_Standalone --parallel "$(sysctl -n hw.ncpu)" || erro "falha ao compilar."

VST="$ART/VST3/$NOME.vst3"; AU="$ART/AU/$NOME.component"; APP="$ART/Standalone/$NOME.app"
for b in "$VST" "$AU" "$APP"; do [ -d "$b" ] || erro "nao achei $b"; done

# ---------- assinatura ----------
# Sem conta de desenvolvedor da Apple: assinatura local ("-").
# Com conta, defina antes: ASSINA_APP, ASSINA_PKG e PERFIL_NOTARIZACAO.
ID="${ASSINA_APP:--}"
for b in "$VST" "$AU" "$APP"; do
    if [ "$ID" = "-" ]; then codesign --force --deep -s - "$b" || erro "falha ao assinar."
    else codesign --force --deep --options runtime --timestamp --entitlements "$DIR/Mac/entitlements.plist" -s "$ID" "$b" || erro "falha ao assinar."; fi
    codesign --verify --deep --strict "$b" || erro "assinatura invalida em $b"
done
lipo -info "$VST/Contents/MacOS/$NOME"

# ---------- instalador ----------
echo; echo "=== 3/3 Gerando o instalador ==="
TMP="$DIR/build/pkg"; rm -rf "$TMP"; mkdir -p "$TMP/root/Library/Audio/Plug-Ins/VST3" "$TMP/root/Library/Audio/Plug-Ins/Components" "$TMP/root/Applications" "$SAIDA"
ditto "$VST" "$TMP/root/Library/Audio/Plug-Ins/VST3/$NOME.vst3"
ditto "$AU" "$TMP/root/Library/Audio/Plug-Ins/Components/$NOME.component"
ditto "$APP" "$TMP/root/Applications/$NOME.app"
pkgbuild --analyze --root "$TMP/root" "$TMP/comp.plist" || erro "pkgbuild (analise)."
i=0
while /usr/libexec/PlistBuddy -c "Print :$i" "$TMP/comp.plist" >/dev/null 2>&1; do
    /usr/libexec/PlistBuddy -c "Set :$i:BundleIsRelocatable false" "$TMP/comp.plist" 2>/dev/null || /usr/libexec/PlistBuddy -c "Add :$i:BundleIsRelocatable bool false" "$TMP/comp.plist"
    i=$((i + 1))
done
chmod +x "$DIR/Mac/scripts/postinstall"
pkgbuild --root "$TMP/root" --component-plist "$TMP/comp.plist" --scripts "$DIR/Mac/scripts" --identifier com.monstersoundbr.timewarp.pkg --version "$VERSAO" --install-location / "$TMP/MonsterTimeWarp.pkg" || erro "pkgbuild."
PKG="$SAIDA/$NOME v$VERSAO Mac.pkg"; rm -f "$PKG"
if [ -n "$ASSINA_PKG" ]; then productbuild --distribution "$DIR/Mac/distribution.xml" --package-path "$TMP" --sign "$ASSINA_PKG" "$PKG" || erro "productbuild."
else productbuild --distribution "$DIR/Mac/distribution.xml" --package-path "$TMP" "$PKG" || erro "productbuild."; fi
if [ -n "$PERFIL_NOTARIZACAO" ]; then
    xcrun notarytool submit "$PKG" --keychain-profile "$PERFIL_NOTARIZACAO" --wait && xcrun stapler staple "$PKG" || erro "notarizacao."
fi
echo; echo "=== PRONTO! ==="; echo "$PKG"
[ -n "$CI" ] || open "$SAIDA"
