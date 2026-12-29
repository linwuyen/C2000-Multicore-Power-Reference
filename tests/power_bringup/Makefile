CC ?= cc
CFLAGS ?= -std=c11 -Wall -Wextra -Werror -O2

SRC := ../../sysconfig_cpu1
TARGET := build/test_power_bringup

.PHONY: test clean

test: $(TARGET)
	./$(TARGET)

$(TARGET): test_power_bringup.c $(SRC)/power_bringup.c $(SRC)/power_bringup.h stub/driverlib.h stub/device.h
	mkdir -p build
	$(CC) $(CFLAGS) -Istub -I$(SRC) test_power_bringup.c $(SRC)/power_bringup.c -o $@

clean:
	rm -rf build
