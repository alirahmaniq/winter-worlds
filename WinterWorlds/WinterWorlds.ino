#include <Arduino.h>
#include <Wire.h>
#include "pin_config.h"
#include "Arduino_GFX_Library.h"
#include "SensorQMI8658.hpp"
#include "XPowersLib.h"
#include "TouchDrvCSTXXX.hpp"


#include "audio.h"
#include "shake.h"
#include "ui.h"
#include "greeting.h"


SET_LOOP_TASK_STACK_SIZE(48 * 1024);  // the renderer keeps paths on the stack

static const int BOOT_BUTTON_PIN = 0;
static const uint8_t BRIGHTNESS = 200;    // 0..255
static const int32_t QSPI_HZ = 80000000;  // display bus clock (library default is 40 MHz)

// ---------- Hardware ----------
Arduino_DataBus *bus = new Arduino_ESP32QSPI(LCD_CS, LCD_SCLK, LCD_SDIO0, LCD_SDIO1, LCD_SDIO2, LCD_SDIO3);
Arduino_CO5300 *panel = new Arduino_CO5300(bus, LCD_RESET, 0, LCD_WIDTH, LCD_HEIGHT, 6, 0, 0, 0);
// Full-screen PSRAM framebuffer: every frame is drawn here (by g2d), then sent to the panel in one go.
Arduino_Canvas *screenFb = new Arduino_Canvas(LCD_WIDTH, LCD_HEIGHT, panel);
SensorQMI8658 imu;
XPowersPMU pmu;
TouchDrvCST92xx touch;

bool imuOk = false;
bool pmuOk = false;
bool touchOk = false;

#include "decoder.h"
#include "esp_partition.h"
#include "weather.h"
extern "C" const uint16_t globeBG[];
static const esp_partition_t* part;
static uint32_t offsets[1761];
static uint16_t *fb,*base;
static int page=0;
static uint32_t epoch=0, tapAt=0;
static QueueHandle_t events;
static volatile float tilt=0, pitch=0;
static float force=0;
static int style=0;                             // next greeting: a scene starts with its own, then they take turns
static void greet(uint32_t at){if(greeting::start(at,style))style=(style+1)&3;}
static int target=0;                            // scene we are fading to; equals page when settled
static float level=0;                           // scene fade, 0 = black, 1 = full brightness
static uint32_t busyUntil=0;                    // a storm reaction is playing until then
static const float FADE_S=.15f;                 // out and in again: 300 ms
static const float STORM_START=2.f, STORM_STEP=.3f, STORM_MAX=3.2f, STORM_DECAY=.3f;  // settles in 6-8 s
enum Event { PREV=-1, NEXT=1, TAP=2, HOLD=3, STORM=4, JOLT=5, MUSIC=6, TOUCHED=7, SHAKEN=8, SHAKE_ON=9 };
static void emitEvent(int e){xQueueSend(events,&e,0);}
static void __attribute__((optimize("O2"))) drawActor(){
  const ActorFrame& f=decoder::current();
  if(f.n<0)return;
  const uint32_t *runs=(uint32_t*)(f.packet+4);
  for(int i=0,count=*(uint16_t*)f.packet;i<count;i++){
    uint32_t v=runs[i],y=v>>18,x=(v>>9)&511,e=v&511;
    if(y<384&&x<e&&e<=432)memcpy(fb+(y+23)*466+x+17,f.sprite+y*432+x,(e-x)*2);
  }
}
static uint16_t *views[2];                      // one is drawn while the other is being sent
static int drawing=0;
static SemaphoreHandle_t sendStart,sendDone;
static volatile int sendLight=0;                // panel brightness that goes with the frame
static volatile uint32_t sendUs=0;
// Core 0 owns the panel after start-up, so nothing else may use the display bus.
static void screenTask(void*){
  int light=-1;
  for(;;){
    xSemaphoreTake(sendStart,portMAX_DELAY);
    const int64_t t=esp_timer_get_time();
    if(light!=sendLight){light=sendLight;panel->setBrightness(light);}
    panel->draw16bitRGBBitmap(0,0,views[drawing^1],466,466);
    sendUs=esp_timer_get_time()-t;
    xSemaphoreGive(sendDone);
  }
}
static void showFrame(){
  xSemaphoreTake(sendDone,portMAX_DELAY);       // the previous frame has left
  sendLight=int(BRIGHTNESS*level);
  drawing^=1;fb=views[drawing];
  xSemaphoreGive(sendStart);
}
static int frameAt(uint32_t t){return (page?320+(page-1)*480:0)+((t-epoch)/50)%(page?480:320);}
static uint32_t stepUs[6];  // average time per drawing step, shown in the serial log
struct StepTimer{int64_t t=esp_timer_get_time();void mark(int i){int64_t n=esp_timer_get_time();stepUs[i]+=n-t;t=n;}};
static void selectPage(int n){
  page=(n+4)%4; style=page; epoch=millis(); tapAt=0;force=0;busyUntil=0;greeting::stop();
  memcpy(base,globeBG+page*466*466,466*466*2);
  decoder::reset(frameAt(epoch));
  Serial.printf("page %d\n",page+1);
}

static volatile uint32_t touchIntMs = 0;
static volatile bool touchIntFlag = false;
static const bool TOUCH_DEBUG = false;  // temporary: log touches to the serial port

static void IRAM_ATTR onTouchInt() {
  touchIntMs = millis();
  touchIntFlag = true;
}

static void pollTouch() {
  static bool down=false, held=false, note=false; static uint32_t start=0;
  static int16_t x0, y0, lx, ly;
  if (touchIntFlag) {
    touchIntFlag = false;
    int16_t xs[2], ys[2];
    uint8_t n = touch.getPoint(xs, ys, 1);
    if (n == 0) {  // the chip sometimes answers before its data is ready: try once more
      delayMicroseconds(3000);
      n = touch.getPoint(xs, ys, 1);
    }
    if (n > 0) {
      if (!down) { down = true; held = false; start=millis(); x0 = xs[0]; y0 = ys[0]; note = ui::visible() && ui::onNote(x0, y0); emitEvent(TOUCHED); if (TOUCH_DEBUG) Serial.printf("[touch] down %d,%d\n", x0, y0); }
      lx = xs[0];
      ly = ys[0];
    } else if (TOUCH_DEBUG) {
      Serial.println("[touch] int but no point");
    }
  }
  const uint32_t pulse = touchIntMs, idle = millis() - pulse;  // read the pulse time first: the interrupt can move it
  if (down && !held && !note && millis() - start >= 680 && idle <= 80 && abs(lx - x0) < 25 && abs(ly - y0) < 25) {
    held = true;  // fires while the finger is still down
    emitEvent(HOLD);
  }
  if (down && idle > 80) {  // finger lifted
    down = false;
    const int dx = lx - x0, dy = ly - y0;
    const bool sw = !held && max(abs(dx), abs(dy)) >= 40;  // any direction: left or up = next scene
    if (sw) emitEvent((abs(dx) > abs(dy) ? dx : dy) < 0 ? NEXT : PREV);
    else if (!held) emitEvent(note ? MUSIC : TAP);
    if (TOUCH_DEBUG) Serial.printf("[touch] up %d,%d  dx=%d dy=%d -> %s\n", lx, ly, dx, dy, sw ? "SWIPE" : "no swipe");
  }
}
static bool bootButtonPressed() {
  static bool wasDown = false;
  static uint32_t lastChange = 0;
  const bool down = digitalRead(BOOT_BUTTON_PIN) == LOW;
  if (down != wasDown && millis() - lastChange > 30) {
    lastChange = millis();
    wasDown = down;
    return down;  // report the press, not the release
  }
  return false;
}

static bool pwrButtonPressed() {
  static uint32_t lastPoll = 0;
  if (!pmuOk || millis() - lastPoll < 50) return false;
  lastPoll = millis();
  pmu.getIrqStatus();
  const bool pressed = pmu.isPekeyShortPressIrq();
  pmu.clearIrqStatus();
  return pressed;
}

void inputs(void*);
void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println("\nWinter Worlds 1.5");

  pinMode(BOOT_BUTTON_PIN, INPUT_PULLUP);
  Wire.begin(IIC_SDA, IIC_SCL);

  pmuOk = pmu.begin(Wire, AXP2101_SLAVE_ADDRESS, IIC_SDA, IIC_SCL);
  if (pmuOk) {
    pmu.disableIRQ(XPOWERS_AXP2101_ALL_IRQ);
    pmu.clearIrqStatus();
    pmu.enableIRQ(XPOWERS_AXP2101_PKEY_SHORT_IRQ);
  }
  Serial.printf("PMU (AXP2101): %s\n", pmuOk ? "ok" : "NOT FOUND");

  imuOk = imu.begin(Wire, QMI8658_L_SLAVE_ADDRESS, IIC_SDA, IIC_SCL);
  if (imuOk) {
    imu.configAccelerometer(SensorQMI8658::ACC_RANGE_4G, SensorQMI8658::ACC_ODR_250Hz, SensorQMI8658::LPF_MODE_0);
    imu.enableAccelerometer();
  }
  Serial.printf("IMU (QMI8658): %s\n", imuOk ? "ok" : "NOT FOUND");

  touch.setPins(TP_RST, TP_INT);
  touchOk = touch.begin(Wire, 0x5A, IIC_SDA, IIC_SCL);
  if (touchOk) {
    touch.setMaxCoordinates(466, 466);
    touch.setMirrorXY(true, true);
    attachInterrupt(TP_INT, onTouchInt, FALLING);
  }
  Serial.printf("Touch (CST9217): %s\n", touchOk ? "ok" : "NOT FOUND");
  if (!screenFb->begin(QSPI_HZ)) abort();
  panel->setBrightness(0);  // loop() fades the first scene in
  views[0]=fb=screenFb->getFramebuffer();views[1]=(uint16_t*)heap_caps_aligned_alloc(16,466*466*2,MALLOC_CAP_SPIRAM);
  sendStart=xSemaphoreCreateBinary();sendDone=xSemaphoreCreateBinary();
  base=(uint16_t*)ps_malloc(466*466*2);
  events=xQueueCreate(12,sizeof(int));
  part=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_ANY,"ffat");
  char sig[4];
  if(!events||!fb||!views[1]||!sendStart||!sendDone||!base||!part||esp_partition_read(part,0,sig,4)!=ESP_OK||
    memcmp(sig,"WW20",4)||esp_partition_read(part,16,offsets,sizeof offsets)!=ESP_OK||offsets[1760]>part->size||!decoder::begin(part,offsets)){
    for(;;){Serial.println("Missing Winter Worlds data or PSRAM");delay(1000);}
  }
  xSemaphoreGive(sendDone);
  xTaskCreatePinnedToCore(screenTask,"screen",4096,nullptr,1,nullptr,0);
  Serial.printf("audio %d\n",audio::begin());
  xTaskCreatePinnedToCore(inputs,"controls",6144,nullptr,2,nullptr,0);
  selectPage(0);
  ui::show(millis());
  greet(millis()+1200);  // greet once at power-on
}
void inputs(void*){
  static ShakeDetector shake;
  uint32_t lastTouch=0;
  for(;;){
    if(touchOk&&millis()-lastTouch>=10){lastTouch=millis();pollTouch();}
    float x,y,z;
    if(imuOk&&imu.getDataReady()&&imu.getAccelerometer(x,y,z)){
      tilt=tilt*.955f+.045f*constrain(x,-1.f,1.f);
      pitch=pitch*.955f+.045f*constrain(y,-1.f,1.f);
      switch(shake.update(x,y,z,millis())){
        case SHAKE_JOLT: emitEvent(JOLT); break;
        case SHAKE_START: emitEvent(SHAKEN); break;
        case SHAKE_MORE: emitEvent(SHAKE_ON); break;
        default: break;
      }
    }
    if(bootButtonPressed())emitEvent(NEXT);
    if(pwrButtonPressed())emitEvent(MUSIC);
    vTaskDelay(pdMS_TO_TICKS(4));
  }
}
void loop(){
  static uint32_t last=0,stats=0,count=0;
  uint32_t now=millis();
  if(now-last<50){delay(1);return;}
  float dt=min(.14f,(now-last)*.001f);last=now;
  if(Serial.available()){
    int c=Serial.read();if(c>='1'&&c<='4'){target=c-'1';audio::select(target);ui::show(now);}
    if(c=='s')emitEvent(4);if(c=='m')emitEvent(6);if(c=='l')emitEvent(3);if(c=='t')emitEvent(2);if(c=='j')emitEvent(JOLT);if(c=='k')emitEvent(SHAKEN);if(c=='h')greet(now);
  }
  int e;while(xQueueReceive(events,&e,0)){
    if(e==TOUCHED){ui::show(now);continue;}
    if(e==NEXT||e==PREV){target=(target+e+4)%4;tapAt=0;audio::select(target);ui::show(now);continue;}
    if(e==MUSIC){audio::toggle(target);ui::show(now);continue;}
    if(page!=target)continue;  // changing scenes: ignore actions
    if(e==TAP){if(tapAt&&now-tapAt<345){e=STORM;tapAt=0;}else tapAt=now;}
    if(e==HOLD){const int special[]={9700,10300,16000,16850};epoch=now-special[page];tapAt=0;busyUntil=0;}
    if(e==JOLT)force=max(force,.7f);
    if(e==SHAKE_ON)force=min(STORM_MAX,max(force,STORM_START)+STORM_STEP);
    if(e==SHAKEN)greet(now+700);  // the storm first, then the message
    if(e==STORM||e==SHAKEN){
      force=max(force,e==STORM?2.4f:STORM_START);
      if((int32_t)(now-busyUntil)>=0){  // one reaction at a time; let it finish
        const int from[]={1800,5860,16000,6030},to[]={7200,7800,20800,9500};
        epoch=now-from[page];busyUntil=now+to[page]-from[page];
      }
    }
  }
  if(tapAt&&now-tapAt>=345){const int at[]={0,250,3720,3520};epoch=now-at[page];tapAt=0;busyUntil=0;}
  if(page!=target){level-=dt/FADE_S;if(level<=0){level=0;selectPage(target);}}
  else level=min(1.f,level+dt/FADE_S);
  audio::service(now);
  now=millis();
  StepTimer timer;
  decoder::collect();                  // unpacked while the last frame was being drawn
  static uint8_t turns=0;
  if(++turns>=20){turns=0;xSemaphoreTake(sendDone,portMAX_DELAY);delay(2);xSemaphoreGive(sendDone);}  // core 0 rests, so its watchdog stays quiet
  decoder::request(frameAt(now+50));   // the next one, ready in time for the next pass
  timer.mark(0);
  atmosphere(fb,base,page,now*.001f,dt,tilt,pitch,force);
  timer.mark(1);
  greeting::sparkle(fb,now);
  timer.mark(2);
  drawActor();
  timer.mark(3);
  foreground();
  greeting::message(fb,now);
  ui::draw(fb,target,audio::playing(target),now);
  timer.mark(4);
  showFrame();timer.mark(5); force*=expf(-dt*STORM_DECAY);
  ++count;
  if(now-stats>=3000){
    Serial.printf("WW page=%d fps=%.1f storm=%.2f music=%d frame=%d touch=%d imu=%d\n",page+1,1000.f*count/(now-stats),force,audio::playing(page),decoder::current().n,touchOk,imuOk);
    Serial.printf("  ms: wait for character %.1f, scene %.1f, fireworks %.1f, actor %.1f, snow+text %.1f, wait for screen %.1f | core 0: unpack %.1f, send %.1f\n",
      stepUs[0]/1e3f/count,stepUs[1]/1e3f/count,stepUs[2]/1e3f/count,stepUs[3]/1e3f/count,stepUs[4]/1e3f/count,stepUs[5]/1e3f/count,decoder::lastUs()/1e3f,sendUs/1e3f);
    memset(stepUs,0,sizeof stepUs);count=0;stats=now;
  }
}

