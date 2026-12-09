# Currency converter application. The baseline demo_*.c / ui_pixel*.c sources stay
# in this folder for the repository's host tests but are not built into this app.
idf_component_register(
    SRCS "main.c"
         "fx_model.c"
         "fx_store.c"
         "fx_ui.c"
         "home_ui.c"
    INCLUDE_DIRS "."
    REQUIRES bsp esp_hw_support esp_timer nvs_flash
)
