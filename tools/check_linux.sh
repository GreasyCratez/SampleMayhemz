#!/usr/bin/env bash
# Sample Mayhemz: the probe and the files test under ASan/UBSan, and the files test under TSan. Linux or WSL, from the project
# folder:   python tools/files_test.py   then   wsl -- bash tools/check_linux.sh
set -u
F="-std=c++17 -g -I../../framework -Isrc"
O=build/linux/san
mkdir -p $O build/tmp build/demos
g++ $F -O1 -fsanitize=address,undefined -fno-omit-frame-pointer tests/probe.cpp -o $O/probe -lpthread & a=$!
g++ $F -O1 -fsanitize=address,undefined -shared -fPIC src/SampleMayhemz.cpp -o $O/asan.so & b=$!
wait $a || exit 1; wait $b || exit 1
g++ $F -O1 -fsanitize=thread -shared -fPIC src/SampleMayhemz.cpp -o $O/tsan.so & c=$!
g++ $F -O1 -fsanitize=address,undefined tests/files_test.cpp -o $O/files_asan -ldl -lpthread & d=$!
wait $c || exit 1; wait $d || exit 1
g++ $F -O1 -fsanitize=thread tests/files_test.cpp -o $O/files_tsan -ldl -lpthread || exit 1
for p in idle blend scratch clicks load play files state blocks; do
 timeout 900 $O/probe $p > $O/$p.log 2>&1; echo "$p exit $?  reports $(grep -c 'runtime error\|ERROR: Addr\|LeakSan' $O/$p.log)  FAIL $(grep -c '^FAIL' $O/$p.log)"
done
timeout 900 $O/probe fuzz 0 6 > $O/fuzz.log 2>&1; echo "fuzz exit $?  reports $(grep -c 'runtime error\|ERROR: Addr\|LeakSan' $O/fuzz.log)  FAIL $(grep -c '^FAIL' $O/fuzz.log)"
for k in asan tsan; do
 t=$O/$k-tree; rm -rf $t; mkdir -p $t; cp -r build/linux/drive $t/drive
 mv "$t/drive/Sample Mayhemz Samples/Sub/gone.wav" "$t/drive/Sample Mayhemz Samples/Sub/Deep.wav" 2>/dev/null
 v="$t/drive/VST2 Plugins/GreasyCratez - VST - Sample Mayhemz/VST"; cp $O/$k.so "$v/sample-mayhemz.so"
 (cd $t; timeout 600 ../files_$k "drive/VST2 Plugins/GreasyCratez - VST - Sample Mayhemz/VST/sample-mayhemz.so" "drive/Sample Mayhemz Samples" > ../files_$k.log 2>&1; echo "files $k exit $?  FAIL $(grep -c FAIL ../files_$k.log)  reports $(grep -c 'WARNING: Thread\|runtime error\|ERROR: Addr\|LeakSan' ../files_$k.log)")
done
