#include <glib.h>

#include "libCacheSim/evictionAlgo.h"

static void test_last_use(common_cache_params_t settings, const char *options,
                          bool keep) {
  cache_t *cache = BeladySize_init(settings, options);
  request_t req = {.obj_id = 1, .obj_size = 1, .next_access_vtime = 2};
  g_assert_false(cache->get(cache, &req));
  req.next_access_vtime = INT64_MAX;
  g_assert_true(cache->get(cache, &req));
  g_assert_cmpint(cache->find(cache, &req, false) != NULL, ==, keep);

  req.obj_id = 2;
  req.next_access_vtime = -1;
  g_assert_false(cache->get(cache, &req));
  g_assert_cmpint(cache->find(cache, &req, false) != NULL, ==, keep);
  cache->cache_free(cache);
}

int main(void) {
  common_cache_params_t settings = default_common_cache_params();
  settings.cache_size = 1;
  settings.hashpower = 4;
  test_last_use(settings, NULL, false);
  test_last_use(settings, "n-sample=4,must-admit=true", true);
  return 0;
}
