CC = gcc
CFLAGS = -Wall -Wextra -std=c99 -g
TARGET = star
SOURCE = star.c

.PHONY: all clean test 

all: $(TARGET)

$(TARGET): $(SOURCE)
	$(CC) $(CFLAGS) -o $(TARGET) $(SOURCE)

clean:
	rm -f $(TARGET) *.star extracted/ -rf
