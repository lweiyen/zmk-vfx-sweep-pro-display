/*
 * Copyright (c) 2020 The ZMK Contributors
 *
 * SPDX-License-Identifier: MIT
 */

#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL); // 使用完整路径

#include "layer_status.h"
#include <lvgl.h>
#include <zmk/display.h>
#include <zmk/endpoints.h>
#include <zmk/event_manager.h>
#include <zmk/events/layer_state_changed.h>
#include <zmk/keymap.h>

// Adjust debounce/delay time in milliseconds
#define LAYER_UPDATE_DELAY_MS 150

static sys_slist_t widgets = SYS_SLIST_STATIC_INIT(&widgets);

struct layer_status_state {
  zmk_keymap_layer_index_t index;
  const char *label;
};

static void set_layer_symbol(lv_obj_t *label, struct layer_status_state state) {

  if (state.label == NULL || strlen(state.label) == 0) {
    char text[16] = {};
    snprintf(text, sizeof(text), "%i", state.index);
    lv_label_set_text(label, text);
  } else {
    char text[20] = {};
    if (strlen(state.label) > 18) {
      snprintf(text, sizeof(text), "%.18s", state.label);
    } else {
      snprintf(text, sizeof(text), "%s", state.label);
    }

    lv_label_set_text(label, text);
  }
}

static void layer_status_update_cb(struct layer_status_state state) {
  struct zmk_widget_layer_status *widget;
  SYS_SLIST_FOR_EACH_CONTAINER(&widgets, widget, node) {
    set_layer_symbol(widget->obj, state);
  }
}

static struct layer_status_state layer_status_get_state(const zmk_event_t *eh) {
  ARG_UNUSED(eh);
  zmk_keymap_layer_index_t index = zmk_keymap_highest_layer_active();

  return (struct layer_status_state){
      .index = index,
      .label = zmk_keymap_layer_name(zmk_keymap_layer_index_to_id(index))};
}

//ZMK_DISPLAY_WIDGET_LISTENER(widget_layer_status, struct layer_status_state,
//                            layer_status_update_cb, layer_status_get_state)

// Delayable work handler that dispatches the widget update
static void delayed_layer_work_handler(struct k_work *work) {
  ARG_UNUSED(work);
  layer_status_update_cb(layer_status_get_state(NULL));
}

K_WORK_DELAYABLE_DEFINE(layer_delay_work, delayed_layer_work_handler);

static void widget_layer_status_init(void) {
  delayed_layer_work_handler(NULL);
}

// Standard ZMK_LISTENER to intercept layer events and schedule the timer
static int delayed_layer_status_cb(const zmk_event_t *eh) {
    if (as_zmk_layer_state_changed(eh)) {
        // k_work_reschedule resets the timer if another layer change happens before expiry
        k_work_reschedule_for_queue(zmk_display_work_q(), &layer_delay_work, K_MSEC(LAYER_UPDATE_DELAY_MS));
    }
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(delayed_layer_listener, delayed_layer_status_cb);
ZMK_SUBSCRIPTION(delayed_layer_listener, zmk_layer_state_changed);

int zmk_widget_layer_status_init(struct zmk_widget_layer_status *widget,
                                 lv_obj_t *parent) {
  widget->obj = lv_label_create(parent);
  lv_obj_set_style_text_font(widget->obj, &lv_font_montserrat_12,
                             LV_PART_MAIN | LV_STATE_DEFAULT);

  sys_slist_append(&widgets, &widget->node);

  widget_layer_status_init();
  return 0;
}

lv_obj_t *zmk_widget_layer_status_obj(struct zmk_widget_layer_status *widget) {
  return widget->obj;
}
