set(srcs "main.c")

if(CONFIG_ESPKVM_LCD)
    list(APPEND srcs "lcd.c")
endif()

# Auto-role: the same image can also run as a plain dongle (boot-time scan
# finds an existing OctoKey hub). The dongle sources are compiled in from
# firmware/dongle unchanged; dongle_embed_ns.h renames their globals so
# they don't collide with the hub's link_*/store_*/lcd_init.
# CONFIG_ESPKVM_AUTO_ROLE=n ("Classic hub") leaves them out entirely.
set(DONGLE_DIR "${CMAKE_CURRENT_LIST_DIR}/../../dongle/main")
set(dongle_srcs "")
if(CONFIG_ESPKVM_AUTO_ROLE)
    set(dongle_srcs "${DONGLE_DIR}/main.c" "${DONGLE_DIR}/link.c" "${DONGLE_DIR}/store.c")
    if(CONFIG_ESPKVM_LCD)
        list(APPEND dongle_srcs "${DONGLE_DIR}/lcd.c")
    endif()
    list(APPEND srcs ${dongle_srcs})
endif()

idf_component_register(
    SRCS ${srcs}
    INCLUDE_DIRS "."
    REQUIRES kvm_proto kvm_crypto kvm_hublink kvm_webui kvm_usbdev kvm_font
             nvs_flash esp_wifi esp_event esp_netif esp_timer lwip driver
)

if(dongle_srcs)
    set_source_files_properties(${dongle_srcs} PROPERTIES
        COMPILE_OPTIONS "-include;${DONGLE_DIR}/dongle_embed_ns.h")
endif()
