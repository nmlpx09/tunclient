CXX       ?= g++
CXXFLAGS  := -std=c++23 -pedantic -Wall -W -Werror -Wextra -I.
LDFLAGS   := -lcrypto -pthread

PREFIX    ?= /usr
DESTDIR   ?=

TARGET_CLIENT := tunnel

DIRS := crypt log poll socket tun utils

COMMON_OBJ := \
	crypt/crypt.o \
	log/syslog.o \
	poll/poll.o \
	socket/socket.o \
	tun/tun.o \
	utils/utils.o

CLIENT_OBJ := main.o $(COMMON_OBJ)

DEPFLAGS = -MMD -MP
COMPILE  = $(CXX) $(DEPFLAGS) $(CXXFLAGS) -c $< -o $@

ALL_DEPS := $(CLIENT_OBJ:.o=.d)

.PHONY: all client clean \
        install install_client \
        uninstall uninstall_client \
        debug release

ifdef DEBUG
CXXFLAGS += -g -O0 -DDEBUG
else
CXXFLAGS += -O3
endif

all: client

client: $(TARGET_CLIENT)

$(TARGET_CLIENT): $(CLIENT_OBJ)
	$(CXX) $^ -o $@ $(LDFLAGS)

main.o: main.cpp
	$(COMPILE)

define compile_rule
$(1)/%.o: $(1)/%.cpp
	$$(COMPILE)
endef

$(foreach dir,$(DIRS),$(eval $(call compile_rule,$(dir))))

-include $(ALL_DEPS)

clean:
	rm -f $(CLIENT_OBJ) $(ALL_DEPS) $(TARGET_CLIENT)

install_client:
	strip $(TARGET_CLIENT)
	install -d $(DESTDIR)$(PREFIX)/bin
	install -m 0755 -s $(TARGET_CLIENT) $(DESTDIR)$(PREFIX)/bin/tun0
	install -m 0755 client.sh $(DESTDIR)$(PREFIX)/bin/tun

uninstall: uninstall_client

uninstall_client:
	rm -f $(DESTDIR)$(PREFIX)/bin/tun0 $(DESTDIR)$(PREFIX)/bin/tun

debug:
	$(MAKE) DEBUG=1 all

release:
	$(MAKE) all
