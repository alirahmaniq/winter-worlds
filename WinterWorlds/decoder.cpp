#include "decoder.h"
#include <Arduino.h>
#include "esp_heap_caps.h"
#include "esp_jpeg_dec.h"
namespace decoder {
static const int W = 432, H = 384, STRIP_BYTES = W * 16 * 2, MAX_PACKET = 20480;  // the largest packet in Globe.bin is 17,620 bytes
static const esp_partition_t* part;
static const uint32_t* offsets;
static ActorFrame slots[2];
static int front = 0;
static bool busy = false;
static volatile int job = -1;
static volatile uint32_t us = 0;
static SemaphoreHandle_t start, done;
static jpeg_dec_handle_t dec = nullptr;
static uint16_t* strip;  // 16 rows in fast internal memory

static bool unpack(int n, ActorFrame& f) {
  const uint32_t at = offsets[n], len = offsets[n + 1] - at;
  if (len > MAX_PACKET || len < 8 || at > part->size - len) return false;
  if (esp_partition_read(part, at, f.packet, len) != ESP_OK) return false;
  const uint16_t* h = (const uint16_t*)f.packet;
  const uint32_t src = 4 + 4 * h[0];
  if (src + h[1] > len || h[1] < 10) return false;
  jpeg_dec_io_t io = {};
  jpeg_dec_header_info_t info = {};
  io.inbuf = f.packet + src;
  io.inbuf_len = h[1];
  if (jpeg_dec_parse_header(dec, &io, &info) != JPEG_ERR_OK || info.width != W || info.height != H) return false;
  int bytes = 0, blocks = 0;
  if (jpeg_dec_get_outbuf_len(dec, &bytes) != JPEG_ERR_OK || bytes > STRIP_BYTES) return false;
  if (jpeg_dec_get_process_count(dec, &blocks) != JPEG_ERR_OK) return false;
  io.outbuf = (uint8_t*)strip;
  const uint32_t* run = (const uint32_t*)(f.packet + 4);
  const uint32_t* end = run + h[0];
  for (int row = 0; blocks > 0; blocks--) {
    if (jpeg_dec_process(dec, &io) != JPEG_ERR_OK) return false;
    const int next = row + io.out_size / (W * 2);
    for (; run < end && int(*run >> 18) < next; run++) {  // keep only the character's own pixels
      const int y = *run >> 18, x = (*run >> 9) & 511, e = *run & 511;
      if (y >= row && y < H && x < e && e <= W) memcpy(f.sprite + y * W + x, strip + (y - row) * W + x, (e - x) * 2);
    }
    row = next;
  }
  return run == end;
}
static void run(void*) {
  for (;;) {
    xSemaphoreTake(start, portMAX_DELAY);
    ActorFrame& f = slots[front ^ 1];
    const int n = job;
    const int64_t t = esp_timer_get_time();
    f.n = unpack(n, f) ? n : -1;
    us = esp_timer_get_time() - t;
    xSemaphoreGive(done);
  }
}
bool begin(const esp_partition_t* p, const uint32_t* o) {
  part = p;
  offsets = o;
  for (ActorFrame& f : slots) {
    f.n = -1;
    f.packet = (uint8_t*)heap_caps_malloc(MAX_PACKET, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (!f.packet) f.packet = (uint8_t*)ps_malloc(MAX_PACKET);
    f.sprite = (uint16_t*)heap_caps_aligned_alloc(16, W * H * 2, MALLOC_CAP_SPIRAM);
    if (!f.packet || !f.sprite) return false;
  }
  jpeg_dec_config_t cfg = DEFAULT_JPEG_DEC_CONFIG();
  cfg.output_type = JPEG_PIXEL_FORMAT_RGB565_LE;
  cfg.block_enable = true;
  strip = (uint16_t*)heap_caps_aligned_alloc(16, STRIP_BYTES, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  start = xSemaphoreCreateBinary();
  done = xSemaphoreCreateBinary();
  return strip && start && done && jpeg_dec_open(&cfg, &dec) == JPEG_ERR_OK &&
         xTaskCreatePinnedToCore(run, "decoder", 12288, nullptr, 1, nullptr, 0) == pdPASS;
}
void request(int n) {
  if (busy) return;
  job = n;
  busy = true;
  xSemaphoreGive(start);
}
void collect() {
  if (!busy) return;
  xSemaphoreTake(done, portMAX_DELAY);
  busy = false;
  if (slots[front ^ 1].n >= 0) front ^= 1;  // a bad frame leaves the previous one on screen
  else Serial.printf("decode failed %d\n", job);
}
void reset(int n) {
  collect();
  slots[0].n = slots[1].n = -1;
  request(n);
  collect();
}
uint32_t lastUs() { return us; }
const ActorFrame& current() { return slots[front]; }
}
