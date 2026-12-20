VIA_ENABLE = yes
LTO_ENABLE = yes

SRC += via_trackball.c trackball_buttons.c
# Only replace report processing. QMK still initializes the PS/2 chip.
LDFLAGS += -Wl,--wrap=ps2_mouse_task
# Keep the call visible to the linker even with LTO enabled.
$(INTERMEDIATE_OUTPUT)/quantum/keyboard.o: NOLTO_CFLAGS += -fno-lto
