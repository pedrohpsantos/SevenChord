set(srcs "main.c" "sc_app.c" "sc_feedback.c" "sc_debug.c" "sc_buttons.c" "sc_strum_task.c" "sc_midi_tx.c" "sc_engine_task.c" "sc_hit_task.c" "sc_sim.c" "sc_bench.c")

# Sources can depend on Kconfig; REQUIRES cannot (it is evaluated before sdkconfig is
# available), so both audio and BLE components are always listed and Kconfig gates them.
if(CONFIG_SEVENCHORD_AUDIO_PDM_POLY)
    list(APPEND srcs "sc_audio_pdm.c")
else()
    list(APPEND srcs "sc_buzzer.c")
endif()
if(CONFIG_SEVENCHORD_LIVE_VIEW)
    list(APPEND srcs "sc_live_view.c")
endif()
if(CONFIG_SEVENCHORD_BLE)
    list(APPEND srcs "sevenchord_ble.c")
endif()

idf_component_register(SRCS ${srcs}
                       INCLUDE_DIRS "."
                       REQUIRES sevenchord_core esp_app_format esp_event esp_timer esp_driver_gpio
                                esp_driver_ledc esp_driver_i2s esp_adc esp_driver_i2c freertos log
                                nvs_flash bt espressif__ble_midi espressif__ble_conn_mgr)

target_compile_options(${COMPONENT_LIB} PRIVATE -Wextra)
