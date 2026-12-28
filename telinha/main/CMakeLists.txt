if(PLACA EQUAL 28)
    set(LETRAS "p_12.c" "p_14.c" "p_20.c" "p_32.c" "abertura_img28.c")
else()
    set(LETRAS "rn_16.c" "rn_20.c" "rn_28.c" "rn_44.c" "abertura_img.c")
endif()
idf_component_register(
    SRCS "main.c" "radio.c" "dsp.c" "ligacao.c" "../../fio/fio.c" "ui.c" "abertura.c" "config_web.c" "lista.c" "busca.c" "redes.c" "controle.c" "nuvem.c" "atualizar.c" "util.c" ${LETRAS}
    INCLUDE_DIRS "." "../../fio"
    REQUIRES placa lvgl nvs_flash esp_wifi esp_netif esp_event esp_http_server esp_http_client esp-tls json app_update mbedtls lwip driver esp_driver_i2s esp_driver_uart esp_timer esp_driver_gpio
    EMBED_TXTFILES "controle.html"
    EMBED_FILES "icone.png"
    PRIV_REQUIRES esp_audio_codec)
target_compile_options(${COMPONENT_LIB} PRIVATE -Wno-format-truncation)
