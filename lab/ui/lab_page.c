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
#include <stdio.h>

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
} s;

typedef enum { EXIT, GENERATE } action_t;

static lv_obj_t *line(const char *text, bool secondary) {
  lv_obj_t *label = theme_create_label(s.body, text, secondary);
  lv_obj_set_width(label, LV_PCT(100));
  lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);
  return label;
}

static void begin(const char *title) {
  lv_obj_clean(s.body);
  lv_obj_scroll_to_y(s.body, 0, LV_ANIM_OFF);
  lv_obj_set_style_text_color(line("SHRINCSnet only", false), highlight_color(),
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
  begin("Receive test coins");
  if (notice)
    line(notice, false);
  line(s.address, false);
  lv_label_set_text_fmt(line("", true), "Key generation  %u ms", s.key_ms);
  line("Keep this session open. Check the address before funding.", true);
  button("Exit and wipe key", EXIT, false);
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
}

static void poll(lv_timer_t *timer) {
  if (!s.done) {
    lv_label_set_text_fmt(s.elapsed, "%u seconds", elapsed_ms(s.started) / 1000);
    return;
  }
  worker_task_wait();
  lv_timer_delete(timer);
  s.poll = NULL;
  if (s.ready)
    receive(NULL);
  else
    welcome("Randomness or key generation failed.");
}

static void start(worker_task_fn_t work, const char *title) {
  begin(title);
  s.elapsed = line("Starting...", true);
  s.done = false;
  s.started = esp_timer_get_time();
  s.poll = lv_timer_create(poll, 200, NULL);
  if (!s.poll || !worker_task_start("shrincs", 24 * 1024, work, &s.done)) {
    if (s.poll)
      lv_timer_delete(s.poll);
    s.poll = NULL;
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
