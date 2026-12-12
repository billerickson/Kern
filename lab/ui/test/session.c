// Exercise the opt-in login page through real LVGL events, worker tasks and
// the simulator's SD API. The outpoint and recipient are deliberately fake.
#include "core/crypto_init.h"
#include "core/wallet.h"
#include "esp_lvgl_port.h"
#include "lab/crypto/lab_crypto.h"
#include "lab/lab_io.h"
#include "pages/login/login.h"
#include "sd_card.h"
#include "sim_sdcard.h"
#include "ui/nav.h"
#include "ui/theme_widgets.h"
#include <assert.h>
#include <lvgl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <wally_address.h>

#define RECEIVE SD_CARD_MOUNT_POINT "/RECEIVE.TXT"
#define REQUEST SD_CARD_MOUNT_POINT "/REQUEST.BIN"
#define SIGNED_FILE SD_CARD_MOUNT_POINT "/SIGNED.TX"

// Count calls across the retry boundary. Each observation follows a worker
// join, so the test thread never reads the count while it is changing.
static int sign_calls;
int __real_lab_sign(const uint8_t *, const uint8_t *, const uint8_t *,
                    uint8_t *);
int __wrap_lab_sign(const uint8_t *sk, const uint8_t *msg, const uint8_t *rnd,
                    uint8_t *sig) {
  sign_calls++;
  return __real_lab_sign(sk, msg, rnd, sig);
}

static void flush(lv_display_t *display, const lv_area_t *area,
                  uint8_t *pixels) {
  (void)area;
  (void)pixels;
  lv_display_flush_ready(display);
}

static lv_obj_t *find_label(lv_obj_t *obj, const char *text) {
  if (lv_obj_has_flag(obj, LV_OBJ_FLAG_HIDDEN))
    return NULL;
  if (lv_obj_check_type(obj, &lv_label_class) &&
      !strcmp(lv_label_get_text(obj), text))
    return obj;
  for (uint32_t i = 0; i < lv_obj_get_child_count(obj); ++i) {
    lv_obj_t *match = find_label(lv_obj_get_child(obj, i), text);
    if (match)
      return match;
  }
  return NULL;
}

static void tick(void) {
  lv_tick_inc(20);
  lv_timer_handler();
}

static lv_obj_t *expect(const char *text) {
  for (int i = 0; i < 1000; ++i) {
    tick();
    lv_obj_t *label = find_label(lv_screen_active(), text);
    if (label)
      return label;
    usleep(10000);
  }
  fprintf(stderr, "Timed out waiting for '%s'\n", text);
  abort();
}

static void tap(const char *name) {
  lv_obj_t *btn = lv_obj_get_parent(expect(name));
  while (btn && !lv_obj_check_type(btn, &lv_button_class))
    btn = lv_obj_get_parent(btn);
  assert(btn);
  lv_obj_send_event(btn, LV_EVENT_CLICKED, NULL);
  tick();
}

static uint8_t *read_file(const char *path, size_t size) {
  size_t len = 0;
  uint8_t *data = NULL;
  assert(sd_card_read_file(path, &data, &len) == ESP_OK);
  assert(data && len == size);
  return data;
}

static void make_request(uint8_t request[121]) {
  tap("Save address");
  expect("Saved RECEIVE.TXT to SD.");
  tap("Save address");
  expect("File already exists. Move it off the card and retry.");

  uint8_t *text = read_file(RECEIVE, 63);
  assert(text[62] == '\n');
  text[62] = 0;
  expect((const char *)text);
  uint8_t script[WALLY_SEGWIT_ADDRESS_PUBKEY_MAX_LEN];
  size_t written = 0;
  assert(wally_addr_segwit_to_bytes((const char *)text, "tb", 0, script,
                                    sizeof(script), &written) == WALLY_OK);
  assert(written == 34 && script[0] == 0x52 && script[1] == 32);
  free(text);

  memcpy(request, "KSN1", 4);
  memset(request + 4, 0x31, 32);
  request[36] = 5;   // Output index
  request[41] = 100; // 25,600 sat
  request[49] = 8;   // 2,048 sat
  memcpy(request + 56, script + 2, 32);
  memset(request + 88, 0x24, 32);
}

static void reject_and_cancel(uint8_t request[121]) {
  assert(sd_card_write_file(REQUEST, request, 121) == ESP_OK);
  tap("Read request");
  expect("Need a 120-byte REQUEST.BIN in the SD card root.");
  request[56] ^= 1;
  assert(sd_card_write_file(REQUEST, request, 120) == ESP_OK);
  tap("Read request");
  expect("Invalid request. Check the network and receive address.");
  request[56] ^= 1;
  assert(sd_card_write_file(REQUEST, request, 120) == ESP_OK);
  tap("Read request");
  expect("Output index  5");
  expect("Input (unverified)  25600 sat\nFee  2048 sat\nSend  23552 sat");
  expect("tb1zysjzgfpyysjzgfpyysjzgfpyysjzgfpyysjzgfpyysjzgfpyysjqz229xc");
  tap("Cancel");
  expect("Read request");
  bool exists;
  assert(sd_card_file_exists(SIGNED_FILE, &exists) == ESP_OK && !exists);
  assert(sign_calls == 0);
}

static void sign_and_retry(uint8_t request[121]) {
  tap("Read request");
  expect("Review test spend");
  // Replace the card contents after rendering. Only vout 5 was reviewed.
  assert(sd_card_write_file(SIGNED_FILE, (const uint8_t *)"old", 3) == ESP_OK);
  request[36] = 4;
  assert(sd_card_write_file(REQUEST, request, 120) == ESP_OK);
  tap("Sign test spend");
  expect("Retry save");
  assert(sign_calls == 1);
  uint8_t *old = read_file(SIGNED_FILE, 3);
  assert(!memcmp(old, "old", 3));
  free(old);
  assert(sd_card_delete_file(SIGNED_FILE) == ESP_OK);
  tap("Retry save");
  expect("Saved SIGNED.TX");
  assert(sign_calls == 1);
  uint8_t *raw = read_file(SIGNED_FILE, 5964);
  // Fixed one-input, one-output witness layout. The public key follows
  // the signature, hash type, script length, push opcode and key type.
  const uint8_t *signature = raw + 96;
  const uint8_t *pk = signature + 5777 + 4;
  lab_request reviewed;
  request[36] = 5;
  assert(lab_parse(request, 120, pk, &reviewed) == 0);
  uint8_t digest[32], expected[6000];
  assert(lab_digest(pk, &reviewed, digest) == 0);
  assert(lab_verify(pk, digest, signature) == 0);
  assert(lab_serialize(pk, &reviewed, signature, expected) == 5964);
  assert(!memcmp(raw, expected, 5964));
  free(raw);
  tap("Done");
}

int main(void) {
  char root[] = "/tmp/kern-shrincs-session-XXXXXX";
  assert(mkdtemp(root) && chdir(root) == 0);
  sim_sdcard_set_data_dir(root);
  assert(crypto_init());
  lv_init();
  lv_display_t *display = lv_display_create(SIM_LCD_H_RES, SIM_LCD_V_RES);
  assert(display);
  static uint8_t pixels[SIM_LCD_H_RES * 40 * 4];
  lv_display_set_buffers(display, pixels, NULL, sizeof(pixels),
                         LV_DISPLAY_RENDER_MODE_PARTIAL);
  lv_display_set_flush_cb(display, flush);
  assert(lvgl_port_lock(0));
  theme_init();
  theme_apply_screen(lv_screen_active());
  login_page_create(lv_screen_active());

  wallet_set_watch_only(WALLET_NETWORK_TESTNET);
  tap("SHRINCSnet lab");
  assert(ui_nav_depth() == 1);
  wallet_clear_watch_only();
  tap("SHRINCSnet lab");
  tap("Create test key");
  uint8_t request[121] = {0};
  make_request(request);
  reject_and_cancel(request);
  sign_and_retry(request);
  tap("Exit and wipe key");
  tap("Keep key");
  tap("Exit and wipe key");
  tap("Wipe and exit");
  expect("SHRINCSnet lab");
  assert(ui_nav_depth() == 1);
  ui_nav_clear();
  lvgl_port_unlock();

  assert(sd_card_delete_file(SIGNED_FILE) == ESP_OK);
  assert(sd_card_delete_file(REQUEST) == ESP_OK);
  assert(sd_card_delete_file(RECEIVE) == ESP_OK);
  assert(sd_card_deinit() == ESP_OK);
  sim_sdcard_set_data_dir(NULL);
  assert(rmdir("kern/mnemonics") == 0 && rmdir("kern/descriptors") == 0);
  assert(rmdir("kern") == 0 && chdir("/") == 0 && rmdir(root) == 0);
  puts("SHRINCSnet session regression passed.");
  return 0;
}
