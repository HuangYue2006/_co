#!/bin/bash
# 編譯所有工具，重新產生各章輸出，並和官方答案比對。用法： bash tools/test.sh
cd "$(dirname "$0")/.." || exit 1
B=build; mkdir -p $B; bad=0
check() { if "${@:2}" >/dev/null; then echo "通過 $1"; else echo "失敗 $1"; bad=1; fi; }
for p in 06/asm 08/vm2asm 10/jack_analyzer 11/jack_compiler tools/cpu_sim tools/vm_sim; do
    gcc -std=c11 -O2 -Wall -Wextra -o $B/$(basename $p) $p.c || exit 1
done

echo "== 第 6 章：和第 5 章官方 .hack 比對；有無符號的版本結果要相同"
for f in 06/*/*.asm; do $B/asm $f ${f%.asm}.hack || bad=1; done
for p in add/Add max/Max rect/Rect; do
    check "$p" diff --strip-trailing-cr 06/$p.hack 05/$(basename $p).hack
done
for p in max/Max rect/Rect pong/Pong; do check "$p = ${p}L" cmp 06/$p.hack 06/${p}L.hack; done

echo "== 第 7、8 章：VM -> asm -> hack，用 CPU 模擬器跑官方 .tst"
for d in 07/*/*/ 08/*/*/; do
    n=$(basename $d)
    $B/vm2asm $d$n.asm $d*.vm && $B/asm $d$n.asm $B/$n.hack && $B/cpu_sim $B/$n.hack --test $d$n.tst || bad=1
done

echo "== 第 10 章：和官方 .xml 比對"
for f in 10/*/*.jack; do
    d=$(dirname $f); n=$(basename $f .jack); mkdir -p $d/output
    $B/jack_analyzer $f $d/output/${n}T.xml $d/output/$n.xml || bad=1
    check "$d/${n}T.xml" diff --strip-trailing-cr $d/${n}T.xml $d/output/${n}T.xml
    check "$d/$n.xml" diff --strip-trailing-cr $d/$n.xml $d/output/$n.xml
done

echo "== 第 9、11、12 章：編譯"
for f in 09/GuessNumber/ 11/*/ 12/ 12/*Test/ 12/MemoryTest/MemoryDiag/; do check "$f" $B/jack_compiler $f*.jack; done

echo "== 第 12 章：自己的編譯器 + 自己的 OS，用 VM 模擬器跑官方 .tst"
for d in 12/ArrayTest 12/MathTest 12/MemoryTest 12/MemoryTest/MemoryDiag; do
    $B/vm_sim 12/*.vm $d/*.vm --test $d/$(basename $d).tst || bad=1
done
[ $bad = 0 ] && echo "全部通過" || echo "有測試失敗"
exit $bad
