# Define directories
BUILD_DIR := build
SRC_DIR := src
INC_DIR := include

# Define the compiler and flags
CC := gcc
CFLAGS := -Wall -Wextra -g -O2

# Find all .c files in src directory
SOURCES := $(wildcard $(SRC_DIR)/*.c)
# Convert src/*.c to build/*.o
OBJECTS := $(patsubst $(SRC_DIR)/%.c, $(BUILD_DIR)/%.o, $(SOURCES))

TARGET = $(BUILD_DIR)/dns

all: $(BUILD_DIR) $(TARGET)

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

# Link object files into executable
$(TARGET): $(OBJECTS)
	$(CC) $(CFLAGS) -o $@ $^
	@echo "Build complete: $(TARGET)"

# Compile .c files to .o files
.DELETE_ON_ERROR:
$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c
	$(CC) $(CFLAGS) -c $< -o $@
	@echo "Compiled: $<"

# prog: dns.o
# 	gcc -o dns dns.o
# 	./dns --resolvers ipv4_public.txt --verbose

# Clean build artifacts
clean:
	rm -rf $(BUILD_DIR) $(TARGET)
	@echo "Cleaned build directory and executable"

# Clean and rebuild
rebuild: clean all

# Print variables (useful for debugging makefile)
print:
	@echo "Sources: $(SOURCES)"
	@echo "Objects: $(OBJECTS)"
	@echo "Target: $(TARGET)"

# Phony targets (not actual files)
.PHONY: all clean rebuild print
