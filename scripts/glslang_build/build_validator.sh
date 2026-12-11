#!/bin/sh
# Builds glslang (mh4n's vendored 16.6.0, GLSL-to-SPIRV only) as a static lib plus a small
# CLI validator for this port's EMITTED GLSL ES 3.20 - the real compiler in the loop
# (the sandbox has no glslangValidator; the driver on the phone showed the 2.0.0 emission
# was broken while my own checks passed - never again my own checks alone).
set -e
cd /home/z/my-project
G=mh4n/native/third_party/glslang
OUT=/home/z/my-project/scripts/glslang_build
mkdir -p "$OUT/obj"
SRCS="$G/glslang/GenericCodeGen/CodeGen.cpp $G/glslang/GenericCodeGen/Link.cpp \
$G/glslang/MachineIndependent/Constant.cpp $G/glslang/MachineIndependent/InfoSink.cpp \
$G/glslang/MachineIndependent/Initialize.cpp $G/glslang/MachineIndependent/IntermTraverse.cpp \
$G/glslang/MachineIndependent/Intermediate.cpp $G/glslang/MachineIndependent/ParseContextBase.cpp \
$G/glslang/MachineIndependent/ParseHelper.cpp $G/glslang/MachineIndependent/PoolAlloc.cpp \
$G/glslang/MachineIndependent/RemoveTree.cpp $G/glslang/MachineIndependent/Scan.cpp \
$G/glslang/MachineIndependent/ShaderLang.cpp $G/glslang/MachineIndependent/SpirvIntrinsics.cpp \
$G/glslang/MachineIndependent/SymbolTable.cpp $G/glslang/MachineIndependent/Versions.cpp \
$G/glslang/MachineIndependent/attribute.cpp $G/glslang/MachineIndependent/glslang_tab.cpp \
$G/glslang/MachineIndependent/intermOut.cpp $G/glslang/MachineIndependent/iomapper.cpp \
$G/glslang/MachineIndependent/limits.cpp $G/glslang/MachineIndependent/linkValidate.cpp \
$G/glslang/MachineIndependent/parseConst.cpp $G/glslang/MachineIndependent/propagateNoContraction.cpp \
$G/glslang/MachineIndependent/reflection.cpp $G/glslang/MachineIndependent/preprocessor/Pp.cpp \
$G/glslang/MachineIndependent/preprocessor/PpAtom.cpp $G/glslang/MachineIndependent/preprocessor/PpContext.cpp \
$G/glslang/MachineIndependent/preprocessor/PpScanner.cpp $G/glslang/MachineIndependent/preprocessor/PpTokens.cpp \
$G/glslang/ResourceLimits/ResourceLimits.cpp $G/glslang/OSDependent/Unix/ossource.cpp"
for f in $SRCS; do
  o="$OUT/obj/$(echo "$f" | tr '/' '_' | sed 's/\.cpp$/.o/')"
  [ -f "$o" ] && [ "$o" -nt "$f" ] && continue
  g++ -std=c++17 -O1 -fPIC -DGLSLANG_OSINCLUDE_UNIX -I"$G" -I"$G/glslang" -c "$f" -o "$o" &
  while [ "$(jobs -r | wc -l)" -ge 6 ]; do wait -n; done
done
wait
ar rcs "$OUT/libglslang.a" "$OUT"/obj/*.o
echo "libglslang.a built: $(du -h "$OUT/libglslang.a" | cut -f1)"
