#!/bin/bash
# Builds the hot module by hand: gcc -O1 over GEN/hot into GEN/hot/hot.dll or hot.so, which
# the TinyCC program loads when GEN/hot/built.txt matches GEN/source.txt (runtime/module_tcc.c).
#   tools/hot-module.sh GEN TCC_DIR PROGRAM_FILE_NAME
# for example tools/hot-module.sh gen build/tcc resettlered4-tcc.exe in an MSYS2 UCRT64 shell
set -e
GEN=$1; TCC=$2; EXE=$3
H=$GEN/hot
rm -rf "$H/obj" && mkdir -p "$H/obj"
FLAGS="-O1 -std=gnu11 -fno-strict-aliasing -fwrapv -w -DS4R_HOT_MODULE -I$GEN -I$H -I$TCC/runtime"
case "$(uname -s)" in
MINGW*|MSYS*) OUT=hot.dll ;;
*) OUT=hot.so; FLAGS="$FLAGS -fPIC" ;;
esac
start=$SECONDS
# three quarters of the cores, so the machine stays usable
JOBS=$(( $(nproc) * 3 / 4 )); [ "$JOBS" -ge 1 ] || JOBS=1
ls "$H"/code_*.c "$H/link.c" | xargs -P "$JOBS" -I{} sh -c "gcc $FLAGS -c -o $H/obj/\$(basename {} .c).o {}"
if [ "$OUT" = hot.dll ]; then
    # what the generated code takes from the program: the first group of exports[] in module_tcc.c
    { echo EXPORTS
      for s in cpu rt_shadow rt_shadow_top rt_yield_pending; do echo "$s DATA"; done
      for s in rt_yield rt_bad_jump rt_bad_ret rt_call rt_div0 rt_fallthrough rt_in8 rt_in16 rt_in32 rt_int \
               rt_jump rt_load_seg rt_noreturn rt_out8 rt_out16 rt_out32 rt_ret_mismatch rt_special rt_unimpl \
               mod_hook rt_bad_hook; do echo "$s"; done
    } > "$H/obj/program.def"
    dlltool -D "$EXE" -d "$H/obj/program.def" -l "$H/obj/libprogram.a"
    gcc -shared -o "$H/$OUT" "$H"/obj/*.o -L"$H/obj" -lprogram
else
    gcc -shared -o "$H/$OUT" "$H"/obj/*.o
fi
cp "$GEN/source.txt" "$H/built.txt" 2>/dev/null || : > "$H/built.txt"
echo "$H/$OUT from $(ls "$H"/code_*.c | wc -l) files on $JOBS cores in $((SECONDS - start)) s"
