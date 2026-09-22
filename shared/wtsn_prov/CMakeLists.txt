idf_component_register(
  SRCS "wtsn_prov.c" "wtsn_wifi.c"
  INCLUDE_DIRS "include"
  PRIV_INCLUDE_DIRS "."
  REQUIRES nvs_flash esp_wifi esp_event esp_netif esp_http_server
)
