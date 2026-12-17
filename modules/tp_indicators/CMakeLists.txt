if(CONFIG_TP_INDICATORS)
  target_sources(app PRIVATE src/tp_indicators.c)
endif()
target_sources_ifdef(CONFIG_TP_POINTING_CYCLE app PRIVATE src/pointing_cycle.c)
