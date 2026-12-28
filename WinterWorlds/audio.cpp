#include "audio.h"

#include <Arduino.h>
#include <ESP_I2S.h>
#include <Preferences.h>
#include <math.h>
#include "adpcm.h"
#include "es8311.h"
#include "pin_config.h"

namespace audio {

// ---------- hardware ----------
static const int SAMPLE_RATE = 16000;
static const int CODEC_VOLUME = 72;  // ES8311 output level 0..100; VOLUME scales on top of this
static const int I2S_MCK_IO = 16, I2S_BCK_IO = 9, I2S_DI_IO = 10, I2S_WS_IO = 45, I2S_DO_IO = 8;

static I2SClass i2s;

extern "C" const uint8_t globeMusic[];         // four {offset, samples} pairs, then the compressed pieces
static const int TRACKS = 4;
static const int FADE = 4800;                   // 300 ms
static const uint32_t SAVE_DELAY_MS = 1500;
static Preferences prefs;
static volatile uint8_t onMask = 15;            // bit n: scene n plays
static volatile int wanted = 0;
static uint8_t savedMask = 15;
static uint32_t changedAt = 0;

static void audioTask(void*) {
  static int16_t buf[512];
  static Adpcm track[TRACKS];
  const uint32_t* list = (const uint32_t*)globeMusic;
  int cur = 0, gain = 0;
  digitalWrite(PA,HIGH);
  for(;;){
    const int want = wanted;
    const uint8_t mask = onMask;
    for(int j=0;j<256;j++){
      if (cur != want && gain == 0) cur = want;  // swap tracks only in silence
      const bool play = cur == want && (mask >> cur & 1);
      gain = constrain(gain + (play ? 1 : -1), 0, FADE);
      int v = 0;
      if (gain) {                                // a paused track keeps its position
        v = track[cur].next(globeMusic + list[cur * 2], list[cur * 2 + 1]) * gain / (FADE * 16 / 5);
      }
      buf[2*j]=buf[2*j+1]=v;
    }
    i2s.write((uint8_t*)buf,sizeof(buf));
  }
}
void select(int scene) { wanted = scene; }
void toggle(int scene) { onMask = onMask ^ (1 << scene); changedAt = millis(); }
bool playing(int scene) { return onMask >> scene & 1; }
void service(uint32_t now) {
  if (onMask == savedMask || now - changedAt < SAVE_DELAY_MS) return;
  savedMask = onMask;
  prefs.putUChar("music", savedMask);
}
static bool codecInit() {
  es8311_handle_t es = es8311_create(0, ES8311_ADDRRES_0);
  if (!es) return false;
  const es8311_clock_config_t clk = {
      .mclk_inverted = false,
      .sclk_inverted = false,
      .mclk_from_mclk_pin = true,
      .mclk_frequency = SAMPLE_RATE * 256,
      .sample_frequency = SAMPLE_RATE,
  };
  if (es8311_init(es, &clk, ES8311_RESOLUTION_16, ES8311_RESOLUTION_16) != ESP_OK) return false;
  if (es8311_sample_frequency_config(es, clk.mclk_frequency, clk.sample_frequency) != ESP_OK) return false;
  return es8311_voice_volume_set(es, CODEC_VOLUME, nullptr) == ESP_OK;
}

bool begin() {
  if (prefs.begin("winter", false)) onMask = savedMask = prefs.getUChar("music", 15) & 15;
  pinMode(PA, OUTPUT);
  digitalWrite(PA, LOW);
  i2s.setPins(I2S_BCK_IO, I2S_WS_IO, I2S_DO_IO, I2S_DI_IO, I2S_MCK_IO);
  if (!i2s.begin(I2S_MODE_STD, SAMPLE_RATE, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO, I2S_STD_SLOT_BOTH)) return false;
  const bool ok = codecInit();
  if(ok) xTaskCreatePinnedToCore(audioTask, "audio", 4096, nullptr, 5, nullptr, 0);
  return ok;
}

}  // namespace audio

