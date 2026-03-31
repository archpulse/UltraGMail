# ╔══════════════════════════════════════════════════╗
# ║  UltraGMail v3.0 — Makefile                      ║
# ║  Arch Linux • GTK4 • libcurl • Pure C             ║
# ║  + decode module, SQLite3, OpenSSL for IMAP IDLE  ║
# ╚══════════════════════════════════════════════════╝

CC      = gcc
CFLAGS  = -Wall -Wextra -O2 -std=c11 -D_GNU_SOURCE \
          $(shell pkg-config --cflags gtk4 libcurl sqlite3 openssl)
LDFLAGS = $(shell pkg-config --libs gtk4 libcurl sqlite3 openssl) -lpthread

TARGET  = ultragmail
VER     = 3.0
APP_NAME = UltraGMail
SRCS    = main.c utils.c network.c ui.c decode.c db.c
OBJS    = $(SRCS:.c=.o)

.PHONY: all clean install run

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^ $(LDFLAGS)
	@echo ""
	@echo "  ⚡ $(APP_NAME) v$(VER) built successfully!"
	@echo "  Run: ./$(TARGET)"
	@echo ""

%.o: %.c ultragmail.h decode.h db.h
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS) $(TARGET)

install: $(TARGET)
	install -Dm755 $(TARGET) /usr/local/bin/$(TARGET)

run: $(TARGET)
	./$(TARGET)
