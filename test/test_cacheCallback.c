#include <glib.h>

#include "libCacheSim/evictionAlgo.h"

static void check_event(void *context, cache_event_t event, obj_id_t id) {
  static const cache_event_t expected[] = {CACHE_EVENT_INSERT, CACHE_EVENT_REMOVE,
                                           CACHE_EVENT_INSERT, CACHE_EVENT_REMOVE};
  static const obj_id_t ids[] = {1, 1, 2, 2};
  size_t *count = context;
  g_assert_cmpuint(*count, <, G_N_ELEMENTS(expected));
  g_assert_cmpint(event, ==, expected[*count]);
  g_assert_cmpuint(id, ==, ids[*count]);
  (*count)++;
}

static void test_events(cache_t *cache) {
  size_t count = 0;
  cache_set_event_callback(cache, check_event, &count);
  request_t req = {.obj_id = 1, .obj_size = 1, .next_access_vtime = 4};
  cache->get(cache, &req);
  req.obj_id = 2;
  req.next_access_vtime = 5;
  cache->get(cache, &req);  // Evicts 1 to make room for 2.
  g_assert_cmpuint(count, ==, 3);
  g_assert_true(cache->remove(cache, 2));
  g_assert_false(cache->remove(cache, 2));
  g_assert_cmpuint(count, ==, 4);
  cache->cache_free(cache);
}

static void count_event(void *context, cache_event_t event, obj_id_t id) {
  (void)event;
  (void)id;
  (*(size_t *)context)++;
}

static void access_object(cache_t *cache, obj_id_t id) {
  request_t req = {.obj_id = id, .obj_size = 1, .next_access_vtime = 10};
  cache->get(cache, &req);
}

/* A copy may run on another thread, so it must not share the callback. */
static void test_copy(cache_t *cache, cache_t *copy, size_t *count) {
  size_t before = *count;
  access_object(copy, 1);
  access_object(copy, 2);  // Evicts 1 to make room for 2.
  g_assert_cmpint(copy->get_n_obj(copy), ==, 1);
  g_assert_cmpuint(*count, ==, before);

  // The copy can have its own callback. The original keeps reporting.
  size_t copy_count = 0;
  cache_set_event_callback(copy, count_event, &copy_count);
  access_object(copy, 3);
  g_assert_cmpuint(copy_count, ==, 2);
  g_assert_cmpuint(*count, ==, before);
  access_object(cache, before + 1);
  g_assert_cmpuint(*count, >, before);
  copy->cache_free(copy);
}

int main(void) {
  common_cache_params_t settings = default_common_cache_params();
  settings.cache_size = 1;
  settings.hashpower = 4;
  cache_init_func_ptr policies[] = {FIFO_init, LRU_init, Sieve_init, Belady_init,
                                    BeladySize_init};
  for (size_t i = 0; i < G_N_ELEMENTS(policies); i++) {
    cache_t *cache = policies[i](settings, NULL);
    size_t count = 0;
    cache_set_event_callback(cache, count_event, &count);
    test_copy(cache, clone_cache(cache), &count);
    test_copy(cache, create_cache_with_new_size(cache, 1), &count);
    cache->cache_free(cache);
    test_events(policies[i](settings, NULL));
  }
  return 0;
}
