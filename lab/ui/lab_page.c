#include "lab_page.h"

#ifdef KERN_SHRINCS_LAB
#include "core/crypto_utils.h"
#include "core/key.h"
#include "core/wallet.h"
#include "lab/crypto/lab_crypto.h"
#include "lab/lab_io.h"
#include "lab/tx/lab_tx.h"
#include "ui/nav.h"
#include "ui/oneshot.h"
#include "ui/theme_widgets.h"
#include "utils/secure_mem.h"
#include "utils/worker_task.h"
#include <esp_timer.h>
#include <inttypes.h>
#include <sd_card.h>
#include <stdio.h>
#ifdef ESP_PLATFORM
#include <fcntl.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <unistd.h>
#endif

#define RECEIVE_PATH SD_CARD_MOUNT_POINT "/RECEIVE.TXT"
#define REQUEST_PATH SD_CARD_MOUNT_POINT "/REQUEST.BIN"
#define SIGNED_PATH SD_CARD_MOUNT_POINT "/SIGNED.TX"
#define RAW_CAPACITY 6000
#define SIGNATURE_SIZE 5777

// Login-only experiment. Nothing here loads a Kern wallet, derives from a
// mnemonic or persists a secret. The nav stack owns teardown on session lock.
static struct {
  lv_obj_t *body;
  lv_obj_t *elapsed;
  ui_oneshot_t action;
  lv_timer_t *poll;
  volatile bool done;
  int64_t started;
  unsigned key_ms;
  bool ready;
  uint8_t sk[82];
  uint8_t pk[48];
  char address[64];
  lab_request request;
  uint8_t *raw;
  int raw_len;
  unsigned sign_ms;
  unsigned verify_ms;
#ifdef ESP_PLATFORM
  unsigned stack_left;
#endif
} s;

typedef enum {
  EXIT,
  GENERATE,
  SAVE_ADDRESS,
  READ_REQUEST,
  SIGN,
  RETRY,
  CANCEL,
  CONFIRM_EXIT
} action_t;

static lv_obj_t *line(const char *text, bool secondary) {
  lv_obj_t *label = theme_create_label(s.body, text, secondary);
  lv_obj_set_width(label, LV_PCT(100));
  lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);
  return label;
}

static void begin(const char *title) {
  lv_obj_clean(s.body);
  lv_obj_scroll_to_y(s.body, 0, LV_ANIM_OFF);
  lv_obj_set_style_text_color(line("SHRINCSnet only  /  Lab 0.2  /  U1", false), highlight_color(),
                              0);
  lv_obj_set_style_text_font(line(title, false), theme_font_medium(), 0);
}

static action_t pending;
static void dispatch(lv_timer_t *timer);

// Defer replacing the body until LVGL has finished dispatching the tap.
static void click(lv_event_t *event) {
  if (s.action.timer || s.poll)
    return;
  pending = (action_t)(uintptr_t)lv_event_get_user_data(event);
  ui_oneshot_start(&s.action, dispatch, 0);
}

static void button(const char *name, action_t action, bool primary) {
  lv_obj_t *btn = theme_create_button(s.body, name, primary);
  lv_obj_set_size(btn, LV_PCT(100), theme_button_height());
  lv_obj_add_event_cb(btn, click, LV_EVENT_CLICKED, (void *)(uintptr_t)action);
}

static void welcome(const char *error) {
  begin("Disposable key");
  if (error)
    line(error, false);
  line("Use worthless test coins only. Never use a real wallet.", false);
  line("A fresh key lives only in RAM. Exit, timeout or power loss erases "
       "access to any remaining coins. There is no recovery.",
       true);
  button("Create test key", GENERATE, true);
  button("Back", EXIT, false);
}

static void receive(const char *notice) {
  SECURE_FREE_BUFFER(s.raw, RAW_CAPACITY);
  s.raw_len = 0;
  secure_memzero(&s.request, sizeof(s.request));
  begin("Receive test coins");
  if (notice)
    line(notice, false);
  line(s.address, false);
  lv_label_set_text_fmt(line("", true), "Key generation  %u ms", s.key_ms);
  line("Keep this session open. Check the address before funding.", true);
  button("Save address", SAVE_ADDRESS, false);
  button("Read request", READ_REQUEST, true);
  button("Exit and wipe key", CONFIRM_EXIT, false);
}

// Refuse oversized files before allocation. Check the actual read length too.
static uint8_t *read_exact(const char *path, size_t expected) {
  uint8_t *data = NULL;
  size_t len = 0;
  if (sd_card_file_size(path, &len) == ESP_OK && len == expected &&
      sd_card_read_file(path, &data, &len) == ESP_OK && len == expected)
    return data;
  free(data);
  return NULL;
}

static bool create_file(const char *path, const uint8_t *data, size_t len) {
#ifdef ESP_PLATFORM
  // FAT VFS maps O_EXCL | O_CREAT to FA_CREATE_NEW. Even a stale file
  // appearing between our existence check and open must survive.
  int fd = open(path, O_WRONLY | O_CREAT | O_EXCL, 0600);
  if (fd < 0)
    return false;
  ssize_t written = write(fd, data, len);
  return close(fd) == 0 && written == (ssize_t)len;
#else
  // The simulator rewrites /sdcard through its own API.
  return sd_card_write_file(path, data, len) == ESP_OK;
#endif
}

static const char *save(const char *path, const uint8_t *data, size_t len) {
  bool exists;
  if (sd_card_init() != ESP_OK || sd_card_file_exists(path, &exists) != ESP_OK)
    return "Cannot access the SD card.";
  if (exists)
    return "File already exists. Move it off the card and retry.";
  if (!create_file(path, data, len))
    return "Write failed. Check for a partial file before retrying.";
  uint8_t *copy = read_exact(path, len);
  bool ok = copy && memcmp(copy, data, len) == 0;
  free(copy);
  return ok ? NULL : "Readback failed. Discard this file and retry.";
}

static void save_address(void) {
  char text[66];
  int len = snprintf(text, sizeof(text), "%s\n", s.address);
  const char *error = save(RECEIVE_PATH, (const uint8_t *)text, len);
  receive(error ? error : "Saved RECEIVE.TXT to SD.");
}

static void review(void) {
  uint8_t *data = sd_card_init() == ESP_OK ? read_exact(REQUEST_PATH, 120) : NULL;
  if (!data) {
    receive("Need a 120-byte REQUEST.BIN in the SD card root.");
    return;
  }
  int result = lab_parse(data, 120, s.pk, &s.request);
  free(data);
  if (result != 0) {
    receive("Invalid request. Check the network and receive address.");
    return;
  }

  const lab_request *req = &s.request;
  char address[64], txid[65], amounts[160];
  lab_address(req->destination, address);
  if (!address[0]) {
    receive("Could not display destination.");
    return;
  }
  for (size_t i = 0; i < sizeof(req->txid); i++)
    snprintf(txid + 2 * i, 3, "%02x", (unsigned)req->txid[i]);
  snprintf(amounts, sizeof(amounts),
           "Input (unverified)  %" PRIu64 " sat\n"
           "Fee  %" PRIu64 " sat\n"
           "Send  %" PRIu64 " sat",
           req->amount, req->fee, req->amount - req->fee);

  begin("Review test spend");
  line("Input transaction ID", true);
  line(txid, false);
  lv_label_set_text_fmt(line("", true), "Output index  %u", (unsigned)req->vout);
  line(amounts, false);
  line("Destination", true);
  line(address, false);
  line("Check the input and address independently. One output, no change.", true);
  button("Cancel", CANCEL, false);
  button("Sign test spend", SIGN, true);
}

static unsigned elapsed_ms(int64_t start) {
  return (unsigned)((esp_timer_get_time() - start) / 1000);
}

static void generate(void) {
  uint8_t seed[48];
  if (crypto_random_bytes(seed, sizeof(seed)) == CRYPTO_OK) {
    int64_t start = esp_timer_get_time();
    s.ready = lab_keygen(seed, s.sk, s.pk) == 0;
    s.key_ms = elapsed_ms(start);
  }
  secure_memzero(seed, sizeof(seed));
  if (!s.ready) {
    secure_memzero(s.sk, sizeof(s.sk));
    return;
  }
  uint8_t root[32];
  lab_root(s.pk, root);
  lab_address(root, s.address);
  if (!s.address[0]) {
    secure_memzero(s.sk, sizeof(s.sk));
    s.ready = false;
  }
}

// Sign the reviewed RAM snapshot. The card can change during review.
static void sign_spend(void) {
  uint8_t digest[32], randomness[16];
  uint8_t *signature = malloc(SIGNATURE_SIZE);
  s.raw = malloc(RAW_CAPACITY);
  if (!signature || !s.raw || lab_digest(s.pk, &s.request, digest) != 0 ||
      crypto_random_bytes(randomness, sizeof(randomness)) != CRYPTO_OK)
    goto cleanup;

  int64_t start = esp_timer_get_time();
  if (lab_sign(s.sk, digest, randomness, signature) != 0)
    goto cleanup;
  s.sign_ms = elapsed_ms(start);
  start = esp_timer_get_time();
  if (lab_verify(s.pk, digest, signature) != 0)
    goto cleanup;
  s.verify_ms = elapsed_ms(start);
  s.raw_len = lab_serialize(s.pk, &s.request, signature, s.raw);

cleanup:
  secure_memzero(randomness, sizeof(randomness));
  secure_memzero(digest, sizeof(digest));
  SECURE_FREE_BUFFER(signature, SIGNATURE_SIZE);
#ifdef ESP_PLATFORM
  s.stack_left = uxTaskGetStackHighWaterMark(NULL);
#endif
}

static void export_spend(void) {
  if (!s.raw || s.raw_len <= 0 || s.raw_len > RAW_CAPACITY) {
    receive("Could not sign and verify. No transaction exported.");
    return;
  }
  const char *error = save(SIGNED_PATH, s.raw, (size_t)s.raw_len);
  begin(error ? "SIGNED.TX not saved" : "Saved SIGNED.TX");
  lv_label_set_text_fmt(line("", false), "Sign  %u ms   Verify  %u ms",
                        s.sign_ms, s.verify_ms);
  lv_label_set_text_fmt(line("", true), "Raw transaction  %u bytes",
                        (unsigned)s.raw_len);
#ifdef ESP_PLATFORM
  lv_label_set_text_fmt(line("", true), "Worker stack spare  %u bytes",
                        s.stack_left);
#endif
  if (error) {
    line(error, false);
    button("Retry save", RETRY, true);
    button("Discard result", CANCEL, false);
  } else {
    line("Signature verified here. Check the transaction on your node "
         "before broadcast.", false);
    button("Done", CANCEL, true);
  }
}

static void poll_work(lv_timer_t *timer) {
  if (!s.done) {
    lv_label_set_text_fmt(s.elapsed, "%u seconds", elapsed_ms(s.started) / 1000);
    return;
  }
  worker_task_wait();
  lv_timer_delete(timer);
  s.poll = NULL;
  if (pending == SIGN)
    export_spend();
  else if (s.ready)
    receive(NULL);
  else
    welcome("Randomness or key generation failed.");
}

static void start(worker_task_fn_t work, const char *title) {
  begin(title);
  s.elapsed = line("Starting...", true);
  s.done = false;
  s.started = esp_timer_get_time();
  s.poll = lv_timer_create(poll_work, 200, NULL);
  if (!s.poll || !worker_task_start("shrincs", 24 * 1024, work, &s.done)) {
    if (s.poll)
      lv_timer_delete(s.poll);
    s.poll = NULL;
    if (s.ready)
      receive("Could not start the worker.");
    else
      welcome("Could not start the worker.");
  }
}

static void dispatch(lv_timer_t *timer) {
  (void)timer;
  switch (pending) {
  case EXIT:
    ui_nav_pop();
    break;
  case GENERATE:
    start(generate, "Creating test key");
    break;
  case SAVE_ADDRESS:
    save_address();
    break;
  case READ_REQUEST:
    review();
    break;
  case SIGN:
    start(sign_spend, "Signing test spend");
    break;
  case RETRY:
    export_spend();
    break;
  case CANCEL:
    receive(NULL);
    break;
  case CONFIRM_EXIT:
    begin("Wipe the test key?");
    line("You will lose access to any remaining test coins.", false);
    button("Keep key", CANCEL, true);
    button("Wipe and exit", EXIT, false);
    break;
  }
}

static void create(lv_obj_t *parent, void (*return_cb)(void), void *arg) {
  (void)return_cb;
  (void)arg;
  s.body = theme_create_scroll_column(parent, theme_default_padding(),
                                      theme_button_spacing());
  welcome(NULL);
}

static void destroy(void) {
  ui_oneshot_cancel(&s.action);
  if (s.poll) {
    worker_task_wait();
    lv_timer_delete(s.poll);
  }
  SECURE_FREE_BUFFER(s.raw, RAW_CAPACITY);
  lv_obj_delete(s.body);
  secure_memzero(&s, sizeof(s));
}

void lab_page_open(void) {
  static const ui_page_ops_t ops = {.create = create, .destroy = destroy};
  if (!s.body && !key_is_loaded() && !wallet_is_initialized() &&
      !wallet_is_watch_only())
    ui_nav_push(&ops, NULL);
}
#endif
