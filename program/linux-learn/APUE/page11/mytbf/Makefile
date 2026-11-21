CFLAGS:= -lpthread
TARGET:=main
all: $(TARGET)

$(TARGET): main.o mytbf.o
	gcc $^ -o $@ $(CFLAGS)

clean: 
	rm -rf *.o $(TARGET)
