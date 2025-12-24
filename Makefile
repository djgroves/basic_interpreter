CC = gcc
CFLAGS = -g -Wall -std=gnu99
LDFLAGS = -lreadline -lm
TARGET = basic
OBJS = basic.o expression.o

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $(TARGET) $(OBJS) $(LDFLAGS)

basic.o: basic.c expression.h
	$(CC) $(CFLAGS) -c basic.c

expression.o: expression.c expression.h
	$(CC) $(CFLAGS) -c expression.c

clean:
	rm -f $(TARGET) $(OBJS)
