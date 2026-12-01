idf_component_register(SRCS "audio_bench.c" PRIV_INCLUDE_DIRS "../../../main"
                       PRIV_REQUIRES sevenchord_core esp_driver_i2s freertos log WHOLE_ARCHIVE)
target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,--wrap=app_main" "-Wl,--wrap=i2s_channel_write")
