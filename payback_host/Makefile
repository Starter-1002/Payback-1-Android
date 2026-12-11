# Compilacion rapida del motor nativo y del programa de pruebas (Linux/macOS). Para Android usa android/ (NDK + Gradle).
CC ?= gcc
CFLAGS ?= -O2 -Wall -Wno-unused-label
LIFT = lifted/hdr_to16bit.c lifted/hdr_strongblur.c lifted/tmap_full_noclip.c
ENG  = engine.c armcore.c hle.c $(LIFT)
all: payback_host
payback_host: main.c $(ENG)
	$(CC) $(CFLAGS) -o $@ main.c $(ENG) -lm
libpayback_engine.so: $(ENG)
	$(CC) $(CFLAGS) -shared -fPIC -o $@ $(ENG) -lm
clean:
	rm -f payback_host libpayback_engine.so
