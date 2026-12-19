CC       ?= cc
CFLAGS   ?= -std=c11 -O2 -Wall -Wextra -Werror -pedantic -Iinclude
LDFLAGS  ?=

SRCS     := src/lang.c src/scanner.c src/store.c src/cli.c src/render.c src/main.c
LIB_SRCS := src/lang.c src/scanner.c src/store.c src/cli.c
OBJS     := $(SRCS:.c=.o)
TARGET   := sigmap
TEST_BIN := test_sigmap

.PHONY: all test demo bench clean install

all: $(TARGET)

$(TARGET): $(SRCS) include/sigmap.h
	$(CC) $(CFLAGS) $(SRCS) -o $(TARGET) $(LDFLAGS)

test: $(TEST_BIN)
	./$(TEST_BIN)

$(TEST_BIN): tests/test_sigmap.c $(LIB_SRCS) include/sigmap.h
	$(CC) $(CFLAGS) tests/test_sigmap.c $(LIB_SRCS) -o $(TEST_BIN) $(LDFLAGS)

demo: $(TARGET)
	./$(TARGET) stats demo
	@echo ""
	./$(TARGET) symbols demo
	@echo ""
	./$(TARGET) todos demo

bench: $(TARGET)
	./$(TARGET) bench . 10

install: $(TARGET)
	install -d $(DESTDIR)/usr/local/bin
	install -m 755 $(TARGET) $(DESTDIR)/usr/local/bin/$(TARGET)

clean:
	rm -f $(TARGET) $(TEST_BIN) $(OBJS)
