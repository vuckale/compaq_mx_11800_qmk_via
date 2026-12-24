VIA_ENABLE = yes
LTO_ENABLE = yes

SRC += via_trackball.c trackball_buttons.c
# Only replace report processing. QMK still initializes the PS/2 chip.
LDFLAGS += -Wl,--wrap=ps2_mouse_task
# Keep the call visible to the linker even with LTO enabled.
$(INTERMEDIATE_OUTPUT)/quantum/keyboard.o: NOLTO_CFLAGS += -fno-lto

# Trackball diagnostics, printed to the QMK console (see the handwired readme):
#   qmk compile -kb vuckale/compaq_mx_11800_qmk_via/handwired -km via -e TRACKBALL_DIAG=yes
# The F401 runs out of USB endpoints once the console is added, so the keyboard
# moves onto the shared endpoint. It won't work in a BIOS or boot menu.
ifeq ($(strip $(TRACKBALL_DIAG)), yes)
    SRC += trackball_diag.c
    CONSOLE_ENABLE = yes
    OPT_DEFS += -DTRACKBALL_DIAG -DKEYBOARD_SHARED_EP
endif
