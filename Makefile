ifeq ($(strip $(DEVKITPPC)),)
$(error "Please set DEVKITPPC in your environment. export DEVKITPPC=<path to>devkitPPC")
endif

include $(DEVKITPPC)/wii_rules

TARGET      := reel-rhythm-deluxe
BUILD       := build
SOURCES     := source
INCLUDES    := include

VPATH       := $(SOURCES)

CFLAGS      := -g -O2 -Wall $(MACHDEP) $(INCLUDE)
LDFLAGS     := -g $(MACHDEP) -Wl,-Map,$(notdir $@).map
LIBS        := -lgrrlib -lfat -lwiiuse -lbte -logc -lm

CFILES      := $(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))
export OFILES := $(CFILES:.c=.o)

all: $(TARGET).dol

$(TARGET).dol: $(TARGET).elf
	elf2dol $< $@

$(TARGET).elf: $(OFILES)
	$(CC) $(LDFLAGS) -o $@ $^ $(LIBS)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -fr $(BUILD) $(OFILES) $(TARGET).elf $(TARGET).dol
