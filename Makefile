CFLAGS ?= -O2 -g
WARN = -Wall -Wextra -Wpedantic -Wshadow
BUILD ?= build
PREFIX ?= /usr/local
CMAKE ?= cmake

TS = vendor/tree-sitter
TSC = vendor/tree-sitter-c

SRC = $(wildcard src/main/*.c)
OBJ = $(SRC:src/main/%.c=$(BUILD)/%.o) $(BUILD)/ts-core.o $(BUILD)/ts-c.o

$(BUILD)/chgen: $(OBJ)
	$(CC) $(CFLAGS) $(LDFLAGS) $^ -o $@

$(BUILD)/%.o: src/main/%.c | $(BUILD)
	$(CC) -std=c23 $(WARN) $(CPPFLAGS) $(CFLAGS) -MMD -MP -I$(TS)/include -c $< -o $@

$(BUILD)/main.o: CPPFLAGS += -I$(BUILD)
$(BUILD)/main.o: $(BUILD)/version.h

# Runs every time, but only changes the file for a new version.
$(BUILD)/version.h: FORCE | $(BUILD)
	@src/version.sh $@

$(BUILD)/ts-core.o: $(TS)/src/lib.c | $(BUILD)
	$(CC) -std=gnu11 -w $(CFLAGS) -I$(TS)/include -I$(TS)/src -c $< -o $@

$(BUILD)/ts-c.o: $(TSC)/src/parser.c | $(BUILD)
	$(CC) -std=gnu11 -w $(CFLAGS) -I$(TSC)/src -c $< -o $@

$(BUILD):
	mkdir -p $@

test: $(BUILD)/chgen
	tests/scan.sh $(BUILD)/chgen
	tests/gen.sh $(BUILD)/chgen $(CC)
	tests/cli.sh $(BUILD)/chgen
	tests/version.sh

# Needs cmake and ninja. CMAKE can be a path.
test-cmake: $(BUILD)/chgen
	tests/cmake.sh $(CMAKE)

install: $(BUILD)/chgen
	install -D -m 755 $(BUILD)/chgen $(DESTDIR)$(PREFIX)/bin/chgen
	install -D -m 644 cmake/chgen-config.cmake \
		$(DESTDIR)$(PREFIX)/lib/cmake/chgen/chgen-config.cmake

clean:
	rm -rf $(BUILD)

.PHONY: test test-cmake install clean FORCE
-include $(OBJ:.o=.d)
