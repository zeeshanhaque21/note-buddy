#include "../note_buddy/src/app/sync_policy.h"
#include <assert.h>
#include <stdio.h>

int main() {
  using namespace syncpolicy;
  State s{};
  assert(!valid(s) && retrySeconds(s) == 0 && !offerSync(s));
  reconcile(s, 0);
  assert(valid(s) && retrySeconds(s) == 0);
  reconcile(s, 3);
  assert(retrySeconds(s) == 300);
  const uint32_t waits[] = {300, 600, 1200, 2400, 0};
  for (uint8_t i = 0; i < MAX_FAILURES; ++i) {
    failed(s);
    assert(s.failures == i + 1 && retrySeconds(s) == waits[i]);
    // Scanning SD or rebooting from deep sleep must not erase retry history.
    reconcile(s, 3);
    assert(s.failures == i + 1);
  }
  assert(offerSync(s));
  failed(s);
  assert(s.failures == MAX_FAILURES && retrySeconds(s) == 0);
  success(s, 2); // One durable acknowledgement, two notes still waiting.
  assert(s.failures == 0 && s.pending == 2 && retrySeconds(s) == 300);
  failed(s);
  success(s, 0);
  assert(s.failures == 0 && !offerSync(s) && retrySeconds(s) == 0);
  failed(s);
  assert(s.failures == 0);
  s = {MAGIC, 2, 255};
  assert(!valid(s) && retrySeconds(s) == 0);
  reconcile(s, 2);
  assert(s.failures == 0 && s.pending == 2);
  puts("PASS: pending reconciliation, partial ACK, backoff, five failures, reset");
}
