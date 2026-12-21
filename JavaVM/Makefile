CXX ?= g++
CXXFLAGS ?= -O2 -g -std=c++17 -Wall -Wno-unused-function -Wno-misleading-indentation -Ivm -Ivm/fonts -Ithird/miniz
CFLAGS ?= -O2 -g -Ivm -Ithird/miniz
VM = vm/heap.cpp vm/class.cpp vm/interp.cpp vm/natives_lang.cpp vm/natives_midp.cpp vm/png.cpp vm/bz_synth.cpp vm/fonts/bz_fonts.cpp
MZ = third/miniz/miniz.c third/miniz/miniz_tinfl.c third/miniz/miniz_tdef.c third/miniz/miniz_zip.c
MZO = $(patsubst third/miniz/%.c,build/mz_%.o,$(MZ))
all: build/bzjvm_pc rt.jar
build/mz_%.o: third/miniz/%.c
	@mkdir -p build; $(CC) $(CFLAGS) -c $< -o $@
build/bzjvm_pc: $(VM) host/pc.cpp vm/*.h $(MZO)
	@mkdir -p build; $(CXX) $(CXXFLAGS) $(VM) host/pc.cpp $(MZO) -o $@ -lm
rt.jar: $(shell find rt/src -name '*.java')
	rm -rf rt/classes; mkdir -p rt/classes
	JAVA_TOOL_OPTIONS= _JAVA_OPTIONS= javac -nowarn -source 8 -target 8 -XDstringConcat=inline -bootclasspath rt/classes -sourcepath rt/src -d rt/classes -encoding UTF-8 $$(find rt/src -name '*.java') 2>&1 | grep -v '^Picked\|warning' || true
	cd rt/classes && rm -f ../../rt.jar && zip -qr -9 ../../rt.jar .
