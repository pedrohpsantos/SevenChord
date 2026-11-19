idf_component_register(SRCS "main.c"
                       INCLUDE_DIRS "."
                       REQUIRES sevenchord_core espressif__ble_midi esp_app_format log)

target_compile_options(${COMPONENT_LIB} PRIVATE -Wextra)
