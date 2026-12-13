// Microphone test: reads the I2S MEMS mic and reports levels as JSON.
// The mic's L/R select pin decides which slot it talks in, so both slots are read and reported;
// the silent one shows ~-120 dBFS or a constant value.
#include "mic.h"
#include <math.h>
#include "driver/i2s.h"

#define MIC_PORT  I2S_NUM_0
#define MIC_BCLK  41
#define MIC_WS    42
#define MIC_DATA  2
#define MIC_RATE  16000
#define BLOCK_MS  50          // one loudness value per block, so a clap shows up as a spike

static bool s_ok = false;
static esp_err_t s_err = ESP_OK;

static bool micInit() {
  if (s_ok) return true;
  i2s_config_t c = {};
  c.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX);
  c.sample_rate = MIC_RATE;
  c.bits_per_sample = I2S_BITS_PER_SAMPLE_32BIT;
  c.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
  c.communication_format = I2S_COMM_FORMAT_STAND_I2S;
  c.intr_alloc_flags = 0;
  c.dma_buf_count = 4;
  c.dma_buf_len = 256;
  i2s_pin_config_t p = {};
  p.mck_io_num = I2S_PIN_NO_CHANGE;
  p.bck_io_num = MIC_BCLK;
  p.ws_io_num = MIC_WS;
  p.data_out_num = I2S_PIN_NO_CHANGE;
  p.data_in_num = MIC_DATA;
  s_err = i2s_driver_install(MIC_PORT, &c, 0, nullptr);
  if (s_err == ESP_OK) s_err = i2s_set_pin(MIC_PORT, &p);
  if (s_err != ESP_OK) { i2s_driver_uninstall(MIC_PORT); return false; }
  // The mic needs a few ms after the clock starts; drop the first ~100 ms of samples.
  static int32_t junk[256];
  size_t got;
  for (int i = 0; i < 13; i++) i2s_read(MIC_PORT, junk, sizeof junk, &got, pdMS_TO_TICKS(100));
  s_ok = true;
  return true;
}

struct Acc { double sum = 0, sq = 0; int32_t peak = 0; uint32_t n = 0; };

static void accAdd(Acc &a, int32_t raw) {
  int32_t v = raw >> 8;                      // 24-bit sample, left-aligned in 32 bits
  a.sum += v; a.sq += (double)v * v; a.n++;
  int32_t m = v < 0 ? -v : v;
  if (m > a.peak) a.peak = m;
}
static double accRms(const Acc &a) {         // RMS with the DC offset removed
  if (!a.n) return 0;
  double mean = a.sum / a.n, var = a.sq / a.n - mean * mean;
  return var > 0 ? sqrt(var) : 0;
}
static double dbfs(double v) { return v > 0 ? 20.0 * log10(v / 8388608.0) : -140.0; }

size_t micReportJson(char *out, size_t n, int ms) {
  if (!micInit()) return snprintf(out, n, "{\"ok\":0,\"err\":\"%s\"}", esp_err_to_name(s_err));
  ms = constrain(ms, BLOCK_MS, 3000);
  const int blocks = ms / BLOCK_MS, perBlock = MIC_RATE * BLOCK_MS / 1000;   // frames per block

  Acc tot[2], blk[2];
  int16_t dbL[60], dbR[60];
  static int32_t buf[256];                   // 128 stereo frames
  int len = snprintf(out, n, "{\"ok\":1,\"rate\":%d,\"ms\":%d,", MIC_RATE, blocks * BLOCK_MS);
  for (int b = 0; b < blocks; b++) {
    blk[0] = Acc(); blk[1] = Acc();
    int frames = 0;
    while (frames < perBlock) {
      size_t got = 0;
      if (i2s_read(MIC_PORT, buf, sizeof buf, &got, pdMS_TO_TICKS(200)) != ESP_OK || !got)
        return snprintf(out, n, "{\"ok\":0,\"err\":\"i2s read timeout\"}");
      for (size_t i = 0; i + 1 < got / 4; i += 2) {
        accAdd(blk[0], buf[i]); accAdd(blk[1], buf[i + 1]);
        accAdd(tot[0], buf[i]); accAdd(tot[1], buf[i + 1]);
      }
      frames += got / 8;
    }
    dbL[b] = (int16_t)lround(dbfs(accRms(blk[0])));
    dbR[b] = (int16_t)lround(dbfs(accRms(blk[1])));
  }
  for (int ch = 0; ch < 2; ch++) {
    const Acc &a = tot[ch];
    len += snprintf(out + len, n - len,
      "\"%s\":{\"rms_dbfs\":%.1f,\"peak_dbfs\":%.1f,\"dc\":%.0f,\"rms\":%.0f,\"peak\":%ld,\"blocks_db\":[",
      ch ? "right" : "left", dbfs(accRms(a)), dbfs(a.peak), a.n ? a.sum / a.n : 0.0, accRms(a), (long)a.peak);
    for (int b = 0; b < blocks && len < (int)n - 8; b++)
      len += snprintf(out + len, n - len, "%s%d", b ? "," : "", ch ? dbR[b] : dbL[b]);
    len += snprintf(out + len, n - len, "]}%s", ch ? "}" : ",");
  }
  return len;
}
