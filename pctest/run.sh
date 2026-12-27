{
cd "$GITHUB_WORKSPACE"; mkdir -p shots; T="$(cygpath -m "$GITHUB_WORKSPACE")"; S(){ python pctest/io.py "$@"; }; N(){ echo "## $(tr '\r\n\t' '  ' | tr -s ' ' | cut -c1-2500)"; }
pip install -q pillow; choco install tesseract -y --no-progress > /dev/null; export PATH="$PATH:/c/Program Files/Tesseract-OCR"
powershell -c "Start-Process -Wait -FilePath './$OUTPUT.exe' -ArgumentList '/S','/D=C:\g'"; { ls -l "$OUTPUT.exe"; du -sm /c/g /c/g/battle; ls /c/g /c/g/controls; ls "$USERPROFILE/Desktop" /c/Users/Public/Desktop; } 2>&1 | N
# this machine has no graphics card, so it gets a slow replacement
gh release download -R pal1000/mesa-dist-win -p "*release-msvc.7z" -D mesa && 7z x -y -omesa mesa/*.7z > /dev/null; cp mesa/x64/{opengl32.dll,libgallium_wgl.dll} /c/g/; export GALLIUM_DRIVER=llvmpipe
cd /c/g; "./Endless Sky.exe" & cd - > /dev/null; sleep 50; S front look 1_first_start; taskkill //F //IM "Endless Sky.exe" > /dev/null; { ls "$APPDATA"/endless-sky*; cat "$APPDATA"/endless-sky-battles/errors.txt; } 2>&1 > /dev/null
C="$APPDATA/endless-sky-battles"; mkdir -p "$C/saves"; mkdir -p "$C/plugins"; cp -r pctest/plugin "$C/plugins/boarding-test"; cp pctest/test.txt "$C/saves/Test.txt"; echo "$(cygpath -m "$C")/saves/Test.txt" > "$C/recent.txt"; cp pctest/preferences.txt "$C/"
cd /c/g; "./Endless Sky.exe" & cd - > /dev/null; sleep 40; S front key e wait 6 key d wait 12 key enter wait 2 key enter wait 2 key enter wait 2 hold l 2
for i in $(seq 1 30); do sleep 8; python pctest/io.py look land | tee land.txt | grep -q "Depart\|Spaceport\|Outfitter" && break; [ $((i%10)) = 0 ] && S hold l 2; done; echo "## landed after $i"; cut -c1-300 land.txt
S key d wait 14 key enter wait 2 key enter wait 2 hold b 2
for i in $(seq 1 60); do grep -q WebView2 "$C/errors.txt" && break; sleep 5; [ $((i%20)) = 0 ] && S look 4_wait_$i key enter wait 1 hold b 2; done; echo "## boarding after $i"
for i in $(seq 1 24); do grep -q "ready after\|failed" "$C/errors.txt" && break; sleep 5; done; sleep 5; S look 5_battle; { tasklist | grep -ic msedgewebview2; tail -4 "$C/errors.txt"; } | N
tasklist | grep -q "Endless Sky" || { echo "## THE GAME IS GONE"; powershell -c "Get-WinEvent -FilterHashtable @{LogName='Application'} -MaxEvents 30 | Where-Object { \$_.ProviderName -match 'Application Error|Windows Error|Hang' } | Select-Object -First 3 | ForEach-Object { \$_.Message }" | N; exit 0; }
S tap Attempt wait 25 look 6_ship tap Board wait 25 look 6_ship key k wait 2 look 7_keys key k wait 1 hold w 2 key esc wait 3 look 8_pause
S tap space wait 4 look 9_ask tap yes wait 5 look 10_after; { ls "$C"; tail -5 "$C/errors.txt"; tasklist | grep -i "endless"; tasklist | grep -ic msedgewebview2; } | N; taskkill //F //IM "Endless Sky.exe" > /dev/null; true

} 2>&1 | tee report.txt
tr '\r\n' '  ' < report.txt | tr -s ' ' | fold -w 3800 | head -9 | while read -r l || [ -n "$l" ]; do echo "::notice::$l"; done
