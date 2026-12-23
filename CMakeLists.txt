if(CONFIG_ZMK_DISPLAY AND CONFIG_ZMK_DISPLAY_STATUS_SCREEN_CUSTOM AND NOT CONFIG_NICE_VIEW_WIDGET_STATUS)
  target_sources(app PRIVATE src/bongo_cat_screen.c src/bongo_cat_frames.c)
endif()
