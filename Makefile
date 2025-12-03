# =======================
#   SIMULADOR DE SO
# =======================

CC = gcc
CFLAGS = -Wall -Wextra -pthread -g

SRC_DIR = src
BUILD_DIR = build
TARGET = simulador

# Buscar automáticamente todos los .c en src/
SRCS = $(wildcard $(SRC_DIR)/*.c)

# Reemplazar src/*.c → build/*.o
OBJS = $(SRCS:$(SRC_DIR)/%.c=$(BUILD_DIR)/%.o)

# Regla por defecto
all: $(TARGET)

# Enlazar
$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^

# Compilar objetos en build/
$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

# Limpiar objetos
clean:
	rm -f $(BUILD_DIR)/*.o

# Limpiar todo
distclean: clean
	rm -f $(TARGET)

.PHONY: all clean distclean
