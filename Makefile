CC = gcc

CFG = $(shell pkg-config --cflags --libs gstreamer-1.0)

TARGET = gstream
SRC = gstream.c

all:
	$(CC) $(SRC) -o $(TARGET) $(CFG)

clean:
	rm -f $(TARGET)