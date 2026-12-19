if(CONFIG_TP_KBD_LED)
  target_sources(app PRIVATE src/tp_kbd_led.c)
endif()
target_sources_ifdef(CONFIG_TP_POINTING_CYCLE app PRIVATE src/pointing_cycle.c)
