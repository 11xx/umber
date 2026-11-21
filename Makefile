# umber as a static library. The shaders are compiled ahead (shaders/generate.sh); this needs a C11
# compiler, the Vulkan headers, FreeType and HarfBuzz. The Vulkan loader is loaded at run time
# (libvulkan.so.1), so nothing links it.
CC ?= cc
CFLAGS ?= -O2 -g
OUT ?= build
PKGS = freetype2 harfbuzz
override CFLAGS += -std=c11 -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers -Iinclude -Isrc $(shell pkg-config --cflags vulkan $(PKGS))
SOURCES = src/core.c src/text.c src/vulkan.c
OBJECTS = $(SOURCES:src/%.c=$(OUT)/%.o)

$(OUT)/libumber.a: $(OBJECTS)
	ar rcs $@ $^

$(OUT)/%.o: src/%.c src/backend.h src/text.h src/shaders.h include/umber.h include/umber_vulkan.h
	@mkdir -p $(OUT)
	$(CC) $(CFLAGS) -c $< -o $@

libs:
	@echo $(shell pkg-config --libs $(PKGS)) -lm -pthread -ldl

SANITIZERS = -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer

sanitized:
	@$(MAKE) --no-print-directory OUT=$(OUT)/sanitized CFLAGS='-O0 -g $(SANITIZERS)' $(OUT)/sanitized/libumber.a

sanitized-libs:
	@echo $(SANITIZERS) $(shell pkg-config --libs $(PKGS)) -lm -pthread -ldl

clean:
	rm -f $(OUT)/*.o $(OUT)/libumber.a $(OUT)/sanitized/*.o $(OUT)/sanitized/libumber.a

.PHONY: libs sanitized sanitized-libs clean
