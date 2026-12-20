CC := gcc

CPPFLAGS := -Iinclude -D_POSIX_C_SOURCE=200809L

CFLAGS := -std=c11 \
          -Wall \
          -Wextra \
          -Wpedantic \
          -Wshadow \
          -Wformat=2 \
          -g \
          -O0 \
          -pthread \
          -MMD \
          -MP

LDLIBS := -pthread

TARGET := event-manager

SRC := $(wildcard src/*.c)
OBJ := $(SRC:src/%.c=build/%.o)
DEP := $(OBJ:.o=.d)

.PHONY: all clean run test

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CC) $(LDFLAGS) $^ -o $@ $(LDLIBS)

build/%.o: src/%.c | build
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

build:
	mkdir -p build

run: $(TARGET)
	mkdir -p data
	./$(TARGET)

test: $(TARGET)
	sh tests/run.sh ./$(TARGET)

clean:
	rm -rf build $(TARGET)

-include $(DEP)
