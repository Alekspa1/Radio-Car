
#include "connect_bluetooth.h"
#include "esp_log.h"
#include "host/ble_hs.h"
#include "motors.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"
#include <string.h>
#include "diod/diod.h"

static const char *TAG = "ble_car";
static uint8_t ble_addr_type;

static int ble_write_cb(uint16_t conn_handle, uint16_t attr_handle,
                        struct ble_gatt_access_ctxt *ctxt, void *arg) {
                          
  if (ctxt->op == BLE_GATT_ACCESS_OP_WRITE_CHR) {
    uint16_t len = OS_MBUF_PKTLEN(ctxt->om);
    if (len >= 2) {
      int8_t speed_data[2] = {0};
      ble_hs_mbuf_to_flat(ctxt->om, speed_data, sizeof(speed_data), NULL);
      ESP_LOGI(TAG, "Received len=%d: left=%d, right=%d", len, speed_data[0], speed_data[1]);
      set_side_speed(0, speed_data[0]);
      set_side_speed(1, speed_data[1]);
        }
    
  }
  return 0;
}
static void ble_app_advertise(void);
static int ble_gap_event(struct ble_gap_event *event, void *arg) {
  if (event->type == BLE_GAP_EVENT_DISCONNECT) {
    ESP_LOGI(TAG, "Phone disconnected, restarting advertising");
    // Останавливаем моторы при потере связи для безопасности!
    set_side_speed(0, 0);
    set_side_speed(1, 0);
    ble_app_advertise();
  }
  return 0;
}
static void ble_app_advertise(void)
{
    struct ble_hs_adv_fields fields = {0};
    fields.flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP; // Обязательные флаги видимости для Android!

    const char *name = ble_svc_gap_device_name();
    fields.name = (uint8_t *)name;
    fields.name_len = strlen(name);
    fields.name_is_complete = 1;
    ble_gap_adv_set_fields(&fields);

    // Дублируем имя в Scan Response для активного сканирования на Android
    struct ble_hs_adv_fields rsp_fields = {0};
    rsp_fields.name = (uint8_t *)name;
    rsp_fields.name_len = strlen(name);
    rsp_fields.name_is_complete = 1;
    ble_gap_adv_rsp_set_fields(&rsp_fields);

    struct ble_gap_adv_params adv_params = {0};
    adv_params.conn_mode = BLE_GAP_CONN_MODE_UND;
    adv_params.disc_mode = BLE_GAP_DISC_MODE_GEN;
    ble_gap_adv_start(ble_addr_type, NULL, BLE_HS_FOREVER, &adv_params, ble_gap_event, NULL);
}
static void ble_on_sync(void) {
  ble_hs_id_infer_auto(0, &ble_addr_type);
  ble_app_advertise();
  ESP_LOGI(TAG, "BLE advertising started as MY_CAR");
}
static const struct ble_gatt_svc_def gatt_svcs[] = {
    {
        .type = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid = BLE_UUID16_DECLARE(0xFFE0),
        .characteristics =
            (struct ble_gatt_chr_def[]){
                {
                    .uuid = BLE_UUID16_DECLARE(0xFFE1),
                    .access_cb = ble_write_cb,
                    .flags = BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_WRITE_NO_RSP,
                },
                {0}},
    },
    {0}};
static void ble_host_task(void *param) {
  nimble_port_run();
  nimble_port_freertos_deinit();
}

void bluetooth(void) {
  ESP_ERROR_CHECK(nimble_port_init());

  ble_hs_cfg.sync_cb = ble_on_sync;

  ble_svc_gap_init();
  ble_svc_gatt_init();
  ble_gatts_count_cfg(gatt_svcs);
  ble_gatts_add_svcs(gatt_svcs);

  ble_svc_gap_device_name_set("MY_CAR");

  nimble_port_freertos_init(ble_host_task);
  diod();
}