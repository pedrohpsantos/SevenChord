idf_component_register(SRCS "main.c" "sevenchord_ble.c"
                       INCLUDE_DIRS "."
                       REQUIRES sevenchord_core espressif__ble_midi espressif__ble_conn_mgr
                                esp_app_format esp_event esp_timer log nvs_flash)

target_compile_options(${COMPONENT_LIB} PRIVATE -Wextra)
