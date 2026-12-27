cd "$GITHUB_WORKSPACE"; mkdir -p shots; T="$(cygpath -m "$GITHUB_WORKSPACE")"; S(){ python pctest/io.py "$@"; }; N(){ echo "::notice::$(tr '\r\n\t' '  ' | tr -s ' ' | cut -c1-3000)"; }
pip install -q pillow; choco install tesseract -y --no-progress > /dev/null; export PATH="$PATH:/c/Program Files/Tesseract-OCR"
powershell -c "Start-Process -Wait -FilePath './$OUTPUT.exe' -ArgumentList '/S','/D=C:\g'"; { ls -l "$OUTPUT.exe"; du -sm /c/g /c/g/battle; ls /c/g; ls "$USERPROFILE/Desktop" /c/Users/Public/Desktop; } 2>&1 | N
# this machine has no graphics card, so it gets a slow replacement
gh release download -R pal1000/mesa-dist-win -p "*release-msvc.7z" -D mesa && 7z x -y -omesa mesa/*.7z > /dev/null; cp mesa/x64/{opengl32.dll,libgallium_wgl.dll} /c/g/; export GALLIUM_DRIVER=llvmpipe
cd /c/g; "./Endless Sky.exe" & cd - > /dev/null; sleep 50; S front look 1_first_start; taskkill //F //IM "Endless Sky.exe" > /dev/null; { ls "$APPDATA"/endless-sky*; cat "$APPDATA"/endless-sky-battles/errors.txt; } 2>&1 | N
C="$APPDATA/endless-sky-battles"; mkdir -p "$C/saves"; mkdir -p "$C/plugins"; cp -r pctest/plugin "$C/plugins/boarding-test"; cp pctest/test.txt "$C/saves/Test.txt"; echo "$(cygpath -m "$C")/saves/Test.txt" > "$C/recent.txt"
cd /c/g; "./Endless Sky.exe" & cd - > /dev/null; sleep 40; S front key e wait 6 look 2_planet key d wait 14 key enter wait 2 key enter wait 2 key enter wait 2 key enter wait 1 look 3_space hold t .8 wait 2 look 3_target hold b .8 wait 25
for i in 1 2 3 4 5 6; do grep -q WebView2 "$C/errors.txt" && break; S key enter wait 1 hold t .8 wait 1 hold b .8 wait 20 look 4_boarding_$i; done
for i in $(seq 1 24); do grep -q "ready after\|failed" "$C/errors.txt" && break; sleep 5; done; S look 5_battle; { tasklist | grep -ic msedgewebview2; cat "$C/errors.txt"; } | N
S key enter wait 1 click .5 .5 wait 20 look 6_inside key k wait 2 look 7_keys key k wait 1 hold w 1 key esc wait 2 look 8_pause; { ls "$C"; cat "$C/errors.txt" | tail -5; tasklist | grep -i "endless"; } | N; taskkill //F //IM "Endless Sky.exe" > /dev/null; true
