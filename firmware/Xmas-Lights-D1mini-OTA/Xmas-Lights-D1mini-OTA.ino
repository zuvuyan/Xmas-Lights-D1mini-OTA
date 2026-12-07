// Neopixel_multitask + xmas sign (Neomatrix) + OTA update
// Created by zuvuyan, 7/12/20
// From https://learn.adafruit.com/multi-tasking-the-arduino-part-3/put-it-all-together-dot-dot-dot
// with code from @Adafruit_NeoMatrix\matrixtest and @D1mini\ArduinoOTA\OTALeds
// Modified for veroboard config D3/D4
// Moved WiFi credentials to secrets.h 6/12/26 (see secrets.example.h)

#include <ESP8266WiFi.h>
#include <ESP8266mDNS.h>
#include <WiFiUdp.h>
#include <ArduinoOTA.h>
#include <ESP8266WebServer.h>
#include <time.h>
#include <TZ.h>  // time-zone strings from the ESP8266 core, e.g. TZ_Europe_London

// WiFi credentials live in secrets.h, which is git-ignored.
// Copy secrets.example.h to secrets.h and fill in your own values.
#include "secrets.h"

// The dusk-to-night schedule needs the sign's approximate position to work out
// sunset. Put SITE_LATITUDE and SITE_LONGITUDE (decimal degrees, north and east
// positive) in secrets.h so they stay out of the public repository.
#if !defined(SITE_LATITUDE) || !defined(SITE_LONGITUDE)
#error "Add SITE_LATITUDE and SITE_LONGITUDE to secrets.h (see secrets.example.h)"
#endif

const char* ssid     = STASSID;
const char* password = STAPSK;

#include <Adafruit_NeoPixel.h>
#include <Adafruit_GFX.h>
#include <Adafruit_NeoMatrix.h>

// Active Neopixel pins
#define MATRIX_PIN D3
#define STRIP_PIN D4
#define STRIP_LENGTH 110  // 60 plus 50


// MATRIX DECLARATION:
// Parameter 1 = width of NeoPixel matrix
// Parameter 2 = height of matrix
// Parameter 3 = pin number (most are valid)
// Parameter 4 = matrix layout flags, add together as needed:
//   NEO_MATRIX_TOP, NEO_MATRIX_BOTTOM, NEO_MATRIX_LEFT, NEO_MATRIX_RIGHT:
//     Position of the FIRST LED in the matrix; pick two, e.g.
//     NEO_MATRIX_TOP + NEO_MATRIX_LEFT for the top-left corner.
//   NEO_MATRIX_ROWS, NEO_MATRIX_COLUMNS: LEDs are arranged in horizontal
//     rows or in vertical columns, respectively; pick one or the other.
//   NEO_MATRIX_PROGRESSIVE, NEO_MATRIX_ZIGZAG: all rows/columns proceed
//     in the same order, or alternate lines reverse direction; pick one.
//   See example below for these values in action.
// Parameter 5 = pixel type flags, add together as needed:
//   NEO_KHZ800  800 KHz bitstream (most NeoPixel products w/WS2812 LEDs)
//   NEO_KHZ400  400 KHz (classic 'v1' (not v2) FLORA pixels, WS2811 drivers)
//   NEO_GRB     Pixels are wired for GRB bitstream (most NeoPixel products)
//   NEO_GRBW    Pixels are wired for GRBW bitstream (RGB+W NeoPixel products)
//   NEO_RGB     Pixels are wired for RGB bitstream (v1 FLORA pixels, not v2)

// Example for NeoPixel Shield.  In this application we'd like to use it
// as a 5x8 tall matrix, with the USB port positioned at the top of the
// Arduino.  When held that way, the first pixel is at the top right, and
// lines are arranged in columns, progressive order.  The shield uses
// 800 KHz (v2) pixels that expect GRB color data.
Adafruit_NeoMatrix matrix = Adafruit_NeoMatrix(32, 8, MATRIX_PIN,
  NEO_MATRIX_TOP     + NEO_MATRIX_LEFT +
  NEO_MATRIX_COLUMNS + NEO_MATRIX_ZIGZAG,
  NEO_GRB            + NEO_KHZ800);

const uint16_t colors[] = {
  matrix.Color(255, 0, 0), matrix.Color(0, 255, 0), matrix.Color(0, 0, 255), matrix.Color(255, 255, 255), matrix.Color(0, 0, 0) };
  
// Text scrolled across the matrix. It can be changed from the web page
// (setMessage() below); it is kept in RAM only, so it returns to the default
// whenever the sign restarts.
#define MESSAGE_MAX 30  // longest message, in characters
#define DEFAULT_MESSAGE "Merry Xmas!"
#define NEW_YEAR_MESSAGE "Happy New Year!"  // the default during January (see seasonalDefault())
char message[MESSAGE_MAX + 1] = DEFAULT_MESSAGE;
bool messageCustom = false;  // true once text has been typed on the web page; the seasonal default is then not used

// What is actually scrolling right now. Normally the message; with the "also
// show the time and days to Xmas" box ticked (showClockMsg) it rotates, one pass
// each, through the message, the time and the days to Xmas. With the "random
// animation" box ticked (showAnimations) one of the matrix animations is added
// at the end of that rotation. Both are RAM only (off after a restart).
bool showClockMsg = false;
bool showAnimations = false;
#define PHASE_TEXT 0  // the message
#define PHASE_TIME 1  // the time
#define PHASE_DAYS 2  // days to Xmas
#define PHASE_ANIM 3  // a random matrix animation (not scrolling text)
uint8_t shownPhase = PHASE_TEXT;
char shownText[40] = DEFAULT_MESSAGE;
uint16_t messageWidth = 0;  // pixel width of shownText, measured by measureShown()

bool clockIsSet();             // defined with the schedule, below
void advanceShownText();       // choose the next thing to show (defined below)
void restartShownText();       // go back to the message and restart the scroll
const char* seasonalDefault(); // the default text for today's date (defined below)
void refreshDefaultMessage();  // switch the default text with the date (defined below)
void startAnimation();         // pick and start a random animation (defined below)
void animationUpdate();        // draw the next animation frame when it is due

// Measure the text so the scroll limit follows it
void measureShown()
{
    int16_t bx, by; uint16_t bw, bh;
    matrix.getTextBounds(shownText, 0, 0, &bx, &by, &bw, &bh);
    messageWidth = bw;
}

// reading A0 for brightness
const int analogInPin = A0;  // ESP8266 Analog Pin ADC0 = A0
int sensorValue = 0;  // value read from the pot

// Brightness control. Adafruit_NeoPixel::setBrightness() rescales the pixel
// data already stored in the buffer, so calling it constantly (as the original
// did, every loop, with a noisy ADC value) slowly degrades colours. Instead the
// pot is sampled at a modest rate, smoothed, and setBrightness() is only called
// when the result has genuinely moved.
#define BRIGHT_SAMPLE_MS  20   // pot sample interval
#define BRIGHT_HYSTERESIS  3   // minimum change (0-255 scale) before re-applying
int32_t adcAverage16 = 0;      // exponential moving average of the ADC, x16
uint8_t appliedBrightness = 0; // last value given to setBrightness()
  
///////////////////////////////////////////////////////////////////////////
// Power limiting
//
// 366 pixels at full white could draw ~22 A, more than even the 10 A supply.
// Before each show() the current is estimated from the pixel data and, if it
// would exceed the budget, the frame is scaled down. The matrix and the strip
// chain share one budget: each is limited to what the other is currently using.
// Estimates are approximate (WS2812B: ~20 mA per colour channel at full, ~1 mA
// idle per pixel); tune the constants below for your hardware.
//
// Two limits apply. With the 10 A bench supply the wiring, not the supply, is
// the limit: a 10 A source can overheat wire or small connectors long before
// it trips.
//  1. DEVICE_MAX_MA: each LED device (the matrix, and the strip chain) is
//     powered through a JST-SM connector rated 3 A per contact, with 22 AWG
//     leads. The 5 V and GND contacts each carry the device's whole current,
//     so each device is held to 2.5 A (about 80% of the connector rating).
//  2. LED_BUDGET_MA: the combined matrix + strip load is held to what the
//     shared 5 V feed can carry, less RESERVE_MA for the D1 Mini. The feed
//     runs along plain VEROBOARD COPPER TRACKS. A single track of 35 um copper
//     (about 1.0-1.2 mm wide between the holes) carries roughly 2.5-3 A for a
//     10-20 C temperature rise (IPC-2221 estimate; thinner copper carries
//     less), so WIRING_MA is 3 A for the whole board, D1 Mini included. The
//     board is wrapped in tinsel, so don't push this. NOTE: the board's slide
//     switch is in series with this feed and its rating is UNKNOWN (small
//     slide switches are often only 0.3-0.5 A). Confirm, bypass or replace it
//     (see docs/hardware.md) and, if it stays, lower WIRING_MA to suit it. To go higher, first
//     reinforce the 5 V and GND runs (tin them heavily, or solder 22 AWG
//     wire along them, or bridge parallel tracks), then raise WIRING_MA and
//     set the supply's own current limit (CC) to match.
#define SUPPLY_MA       10000  // rated supply current (30 V 10 A bench supply, set to 5 V)
#define WIRING_MA        3000  // total the board's 5 V feed (veroboard tracks) can carry
#define RESERVE_MA        250  // D1 Mini (WiFi bursts) and margin, taken out of the feed
#define DEVICE_MAX_MA    2500  // per device: JST-SM 3 A rating, derated
#define FEED_MA          ((SUPPLY_MA < WIRING_MA) ? SUPPLY_MA : WIRING_MA)
#define LED_BUDGET_MA    (FEED_MA - RESERVE_MA)
#define MA_PER_CHANNEL     20  // full-scale current of one colour channel
#define MA_IDLE_PER_PIXEL   1  // quiescent current of one pixel

uint32_t matrixMa = 0;  // estimated current of the matrix as last shown
uint32_t stripMa  = 0;  // estimated current of the strip chain as last shown
uint32_t peakMa   = 0;  // highest matrix + strip estimate seen (reset from the status page)
bool lastLimited   = false;  // the most recent limitCurrent() call had to scale the frame down
bool matrixLimited = false;  // the matrix's last frame was scaled down
bool stripLimited  = false;  // the strip's last frame was scaled down

// Remember the highest combined estimate, for the status page
void notePeak()
{
    const uint32_t total = matrixMa + stripMa;
    if (total > peakMa) peakMa = total;
}

// Estimated current for the data currently in the pixel buffer (3 bytes/pixel)
uint32_t estimateMa(Adafruit_NeoPixel &px)
{
    const uint8_t *p = px.getPixels();
    const uint16_t n = px.numPixels();
    uint32_t sum = 0;
    for (uint16_t i = 0; i < (uint16_t)(n * 3); i++) sum += p[i];
    return (uint32_t)n * MA_IDLE_PER_PIXEL + (sum * MA_PER_CHANNEL + 127) / 255;
}

// Scale the buffer down if it would exceed allowedMa. Returns the resulting estimate.
uint32_t limitCurrent(Adafruit_NeoPixel &px, uint32_t allowedMa)
{
    uint32_t ma = estimateMa(px);
    const uint32_t idle = (uint32_t)px.numPixels() * MA_IDLE_PER_PIXEL;
    lastLimited = (ma > allowedMa && ma > idle);
    if (lastLimited)
    {
        const uint32_t avail = (allowedMa > idle) ? (allowedMa - idle) : 0;
        const uint32_t scale = (avail << 8) / (ma - idle);  // 0..255, 8.8 fixed point
        uint8_t *p = px.getPixels();
        for (uint16_t i = 0; i < (uint16_t)(px.numPixels() * 3); i++)
            p[i] = (uint8_t)(((uint32_t)p[i] * scale) >> 8);
        ma = estimateMa(px);
    }
    return ma;
}

// What one device may use: what the combined budget leaves after the other device
// (never below 1/4 of the budget), and never more than its own connector allows.
uint32_t allowanceMa(uint32_t otherMa)
{
    uint32_t a = (otherMa < LED_BUDGET_MA) ? (LED_BUDGET_MA - otherMa) : 0;
    if (a < LED_BUDGET_MA / 4) a = LED_BUDGET_MA / 4;
    return (a < DEVICE_MAX_MA) ? a : DEVICE_MAX_MA;
}

// Limited show() for the matrix
void showMatrix()
{
    matrixMa = limitCurrent(matrix, allowanceMa(stripMa));
    matrixLimited = lastLimited;
    notePeak();
    matrix.show();
}

///////////////////////////////////////////////////////////////////////////

// Pattern types supported:
enum  pattern { NONE, RAINBOW_CYCLE, THEATER_CHASE, COLOR_WIPE, SCANNER, FADE };
// Patern directions supported:
enum  direction { FORWARD, REVERSE };

int patternindex = 0;  // Holds current pattern number (for cycling in callback)
// Which pattern the strip chain runs. 0 = auto: cycle through all the patterns
// in turn. 1..5 (RAINBOW_CYCLE..FADE) = keep repeating that one pattern. Set
// from the web page; kept in RAM only, so the sign starts in auto after a
// power-up or reset.
int patternMode = 0;

// NeoPattern Class - derived from the Adafruit_NeoPixel class
class NeoPatterns : public Adafruit_NeoPixel
{
    public:

    // Member Variables:  
    pattern  ActivePattern;  // which pattern is running
    direction Direction;     // direction to run the pattern
    
    unsigned long Interval;   // milliseconds between updates
    unsigned long lastUpdate; // last update of position
    
    uint32_t Color1, Color2;  // What colors are in use
    uint16_t TotalSteps;  // total number of steps in the pattern
    uint16_t FadeSteps;   // steps from Color1 to Color2 in one direction (Fade only)
    uint16_t Index;  // current step within the pattern
    
    void (*OnComplete)();  // Callback on completion of pattern
    
    // Constructor - calls base-class constructor to initialize strip
    NeoPatterns(uint16_t pixels, uint8_t pin, uint8_t type, void (*callback)())
    :Adafruit_NeoPixel(pixels, pin, type)
    {
        OnComplete = callback;
    }
    
    // Power-limited show(). Hides Adafruit_NeoPixel::show() so every pattern
    // below is limited without changing its code.
    void show()
    {
        stripMa = limitCurrent(*this, allowanceMa(matrixMa));
        stripLimited = lastLimited;
        notePeak();
        Adafruit_NeoPixel::show();
    }

    // Update the pattern
    void Update()
    {
        if((millis() - lastUpdate) > Interval) // time to update
        {
            lastUpdate = millis();
            switch(ActivePattern)
            {
                case RAINBOW_CYCLE:
                    RainbowCycleUpdate();
                    break;
                case THEATER_CHASE:
                    TheaterChaseUpdate();
                    break;
                case COLOR_WIPE:
                    ColorWipeUpdate();
                    break;
                case SCANNER:
                    ScannerUpdate();
                    break;
                case FADE:
                    FadeUpdate();
                    break;
                default:
                    break;
            }
        }
    }
  
    // Increment the Index and reset at the end
    void Increment()
    {
        if (Direction == FORWARD)
        {
           Index++;
           if (Index >= TotalSteps)
            {
                Index = 0;
                if (OnComplete != NULL)
                {
                    OnComplete(); // call the completion callback
                }
            }
        }
        else // Direction == REVERSE
        {
            // Index is unsigned, so test for 0 *before* decrementing: the
            // original "--Index; if (Index <= 0)" wrapped to 65535 whenever
            // a reverse pattern started at Index 0.
            if (Index == 0)
            {
                Index = TotalSteps-1;
                if (OnComplete != NULL)
                {
                    OnComplete(); // call the completion callback
                }
            }
            else
            {
                --Index;
            }
        }
    }

    // Set direction and put Index at the matching end of the pattern
    // (call after TotalSteps has been set)
    void SetDirection(direction dir)
    {
        Direction = dir;
        Index = (dir == REVERSE) ? TotalSteps-1 : 0;
    }
    
    // Reverse pattern direction
    void Reverse()
    {
        if (Direction == FORWARD)
        {
            Direction = REVERSE;
            Index = TotalSteps-1;
        }
        else
        {
            Direction = FORWARD;
            Index = 0;
        }
    }
    
    // Initialize for a RainbowCycle
    void RainbowCycle(uint8_t interval, direction dir = FORWARD)
    {
        ActivePattern = RAINBOW_CYCLE;
        Interval = interval;
        TotalSteps = 255;
        SetDirection(dir);
    }
    
    // Update the Rainbow Cycle Pattern
    void RainbowCycleUpdate()
    {
        for(int i=0; i< numPixels(); i++)
        {
            setPixelColor(i, Wheel(((i * 256 / numPixels()) + Index) & 255));
        }
        show();
        Increment();
    }

    // Initialize for a Theater Chase
    void TheaterChase(uint32_t color1, uint32_t color2, uint8_t interval, direction dir = FORWARD)
    {
        ActivePattern = THEATER_CHASE;
        Interval = interval;
        TotalSteps = numPixels();
        Color1 = color1;
        Color2 = color2;
        SetDirection(dir);
   }
    
    // Update the Theater Chase Pattern
    void TheaterChaseUpdate()
    {
        for(int i=0; i< numPixels(); i++)
        {
            if ((i + Index) % 3 == 0)
            {
                setPixelColor(i, Color1);
            }
            else
            {
                setPixelColor(i, Color2);
            }
        }
        show();
        Increment();
    }

    // Initialize for a ColorWipe
    void ColorWipe(uint32_t color, uint8_t interval, direction dir = FORWARD)
    {
        ActivePattern = COLOR_WIPE;
        Interval = interval;
        TotalSteps = numPixels();
        Color1 = color;
        SetDirection(dir);
    }
    
    // Update the Color Wipe Pattern
    void ColorWipeUpdate()
    {
        setPixelColor(Index, Color1);
        show();
        Increment();
    }
    
    // Initialize for a SCANNNER
    void Scanner(uint32_t color1, uint8_t interval)
    {
        ActivePattern = SCANNER;
        Interval = interval;
        TotalSteps = (numPixels() - 1) * 2;
        Color1 = color1;
        SetDirection(FORWARD); // the scanner only runs forward; don't inherit a previous pattern's direction
    }

    // Update the Scanner Pattern
    void ScannerUpdate()
    { 
        for (int i = 0; i < numPixels(); i++)
        {
            if (i == Index)  // Scan Pixel to the right
            {
                 setPixelColor(i, Color1);
            }
            else if (i == TotalSteps - Index) // Scan Pixel to the left
            {
                 setPixelColor(i, Color1);
            }
            else // Fading tail
            {
                 setPixelColor(i, DimColor(getPixelColor(i)));
            }
        }
        show();
        Increment();
    }
    
    // Initialize for a Fade. The whole strip fades from color1 to color2 and
    // back again, "cycles" times (steps = steps in one direction, so one full
    // cycle is steps * 2 updates). The pattern ends, and calls OnComplete,
    // after the last cycle. (It used to be a single one-way fade of about 6 s.)
    void Fade(uint32_t color1, uint32_t color2, uint16_t steps, uint8_t interval, uint8_t cycles = 1, direction dir = FORWARD)
    {
        ActivePattern = FADE;
        Interval = interval;
        FadeSteps = steps;
        TotalSteps = steps * 2 * cycles;
        Color1 = color1;
        Color2 = color2;
        SetDirection(dir);
    }

    // Update the Fade Pattern
    void FadeUpdate()
    {
        // Position along the colour ramp: 0 -> FadeSteps -> 0 (triangle wave)
        uint16_t phase = Index % (FadeSteps * 2);
        uint16_t pos = (phase < FadeSteps) ? phase : (FadeSteps * 2 - phase);

        // Linear interpolation between Color1 and Color2
        // Optimise order of operations to minimize truncation error
        uint8_t red = ((Red(Color1) * (FadeSteps - pos)) + (Red(Color2) * pos)) / FadeSteps;
        uint8_t green = ((Green(Color1) * (FadeSteps - pos)) + (Green(Color2) * pos)) / FadeSteps;
        uint8_t blue = ((Blue(Color1) * (FadeSteps - pos)) + (Blue(Color2) * pos)) / FadeSteps;

        ColorSet(Color(red, green, blue));
        show();
        Increment();
    }
   
    // Calculate 50% dimmed version of a color (used by ScannerUpdate)
    uint32_t DimColor(uint32_t color)
    {
        // Shift R, G and B components one bit to the right
        uint32_t dimColor = Color(Red(color) >> 1, Green(color) >> 1, Blue(color) >> 1);
        return dimColor;
    }

    // Set all pixels to a color (synchronously)
    void ColorSet(uint32_t color)
    {
        for (int i = 0; i < numPixels(); i++)
        {
            setPixelColor(i, color);
        }
        show();
    }

    // Returns the Red component of a 32-bit color
    uint8_t Red(uint32_t color)
    {
        return (color >> 16) & 0xFF;
    }

    // Returns the Green component of a 32-bit color
    uint8_t Green(uint32_t color)
    {
        return (color >> 8) & 0xFF;
    }

    // Returns the Blue component of a 32-bit color
    uint8_t Blue(uint32_t color)
    {
        return color & 0xFF;
    }
    
    // Input a value 0 to 255 to get a color value.
    // The colours are a transition r - g - b - back to r.
    uint32_t Wheel(byte WheelPos)
    {
        WheelPos = 255 - WheelPos;
        if(WheelPos < 85)
        {
            return Color(255 - WheelPos * 3, 0, WheelPos * 3);
        }
        else if(WheelPos < 170)
        {
            WheelPos -= 85;
            return Color(0, WheelPos * 3, 255 - WheelPos * 3);
        }
        else
        {
            WheelPos -= 170;
            return Color(WheelPos * 3, 255 - WheelPos * 3, 0);
        }
    }
};

/////////////////////  END CLASS /////////////////////////

void StickComplete();
void startPattern(int index);

// Define a NeoPattern for the stick
//  as well as some completion routines

NeoPatterns Stick(STRIP_LENGTH, STRIP_PIN, NEO_GRB + NEO_KHZ800, &StickComplete);

// Initialize everything and prepare to start
void setup()
{
   
  ///////////////////////// Setup OTA here //////////////////////////////////
  //pinMode(D4, OUTPUT); 
  Serial.begin(115200);
  delay(1000); //wait for port
  Serial.println("Booting");
  WiFi.mode(WIFI_STA);
  WiFi.hostname("xmas8266");  // name shown in the router's client list
  // Don't wait for WiFi here: the lights should run even if the network is
  // down. OTA is started from serviceWiFi() once the connection is up
  // (the original blocked here and rebooted every 5 s until WiFi appeared).
  WiFi.begin(ssid, password);

  // Port defaults to 8266
  ArduinoOTA.setPort(8266);

  // Hostname defaults to esp8266-[ChipID]
  ArduinoOTA.setHostname("xmas8266");

  // No authentication unless OTAPSK is defined in secrets.h
#ifdef OTAPSK
  ArduinoOTA.setPassword(OTAPSK);
#endif

  ArduinoOTA.onStart([]() {
    Serial.println("Start");
  });
  ArduinoOTA.onEnd([]() {
    Serial.println("\nEnd");
  });
  ArduinoOTA.onProgress([](unsigned int progress, unsigned int total) {
    Serial.printf("Progress: %u%%\r", (progress / (total / 100)));
  });
  ArduinoOTA.onError([](ota_error_t error) {
    Serial.printf("Error[%u]: ", error);
    if (error == OTA_AUTH_ERROR) Serial.println("Auth Failed");
    else if (error == OTA_BEGIN_ERROR) Serial.println("Begin Failed");
    else if (error == OTA_CONNECT_ERROR) Serial.println("Connect Failed");
    else if (error == OTA_RECEIVE_ERROR) Serial.println("Receive Failed");
    else if (error == OTA_END_ERROR) Serial.println("End Failed");
  });
  // ArduinoOTA.begin() is called from serviceWiFi() once WiFi is connected.

  //// END OTA Setup ///////////////////

  // Setup a control button (active low).
  // D0 is GPIO16, which has NO internal pull-up on the ESP8266 (the core
  // ignores INPUT_PULLUP there), so the button circuit needs an external
  // pull-up to 3V3. Declared INPUT to say what actually happens.
  pinMode(D0, INPUT);
    
  //////////////// Initialize all the pixelStrips ///////////////////////
	
  Stick.begin();
	
	matrix.begin();
    matrix.setTextWrap(false);
    matrix.setBrightness(50);
    matrix.setTextColor(colors[0]);
    matrix.fillScreen(0);
    matrix.show();

    restartShownText();  // so the scroll limit follows the text

    randomSeed(ESP.random());  // different random colours and animations after every restart

    // Kick off a pattern
    //Ring1.TheaterChase(Ring1.Color(255,255,0), Ring1.Color(0,0,50), 100);
    //Ring2.RainbowCycle(3);
    //Ring2.Color1 = Ring1.Color1;
  	Stick.setBrightness(50); // Set BRIGHTNESS to about 1/5 (max = 255)
    Stick.Scanner(255, 55);

    initBrightness(); // start at the pot's current setting
}

//Declarations for matrix
int x    = matrix.width();
int pass = 0;
uint32_t color = 255; 
unsigned long mlastUpdate = millis(); // last update of matrix position

///////////////////////////////////////////////////////////////////////////
// Matrix animations
//
// With "Also add a random animation" ticked, one of these runs for about 10 s
// (the sleigh until it has crossed the matrix) at the end of each rotation of
// the scrolling text, then the rotation starts again. They are drawn from
// small pixel-art pictures: letters are colours (see artColor()), '.' is off.
// '*' is the twinkling star and 'o' the blinking baubles.
#define ANIM_MS 10000UL   // how long each animation runs
#define SLEIGH_W 31       // width of the sleigh picture

enum { ANIM_LINEUP, ANIM_SLEIGH, ANIM_GARLAND, ANIM_SNOW, ANIM_TWINKLE, ANIM_FIREWORKS, ANIM_COUNT };
const char* const ANIM_NAMES[ANIM_COUNT] = {
    "festive lineup", "sleigh run", "holly garland", "snowfall", "twinkle", "fireworks" };
const uint16_t ANIM_INTERVAL_MS[ANIM_COUNT] = { 120, 130, 120, 100, 100, 90 };  // frame time

// Candy cane, tree with star and baubles, present, snowman (32 x 8)
const char* const ART_LINEUP[8] = {
    ".RWR......*.......Y..Y.....UUU..",
    "W...R....GGG.......YY......W.W..",
    "R...W...GGoGG....RRYYRR....WOW..",
    "...R.....GGG.....RRYYRR....RRR..",
    "...W...GGGGoGG...YYYYYY...WWWWW.",
    "...R..GoGGGGGoG..RRYYRR...WWRWW.",
    "...W.....BBB.....RRYYRR..WWWWWWW",
    "...R.....BBB.....RRYYRR...WWWWW.",
};
// Reindeer pulling the sleigh, facing left, in two galloping frames
const char* const ART_SLEIGH_A[8] = {
    "B.B......B.B...........W.......",
    ".B........B...........RR.......",
    "RBB......BBB..........WW.BB....",
    ".BBBBBB...BBBBBB......RRRBBB...",
    "..BBBBBBR..BBBBBBRRRRRRRRRRRR..",
    "..BBBBBB...BBBBBB.....RRRRRRRR.",
    "..B..B.....B..B......YYYYYYYYYY",
    ".B....B...B....B.....Y........Y",
};
const char* const ART_SLEIGH_B[8] = {
    "B.B......B.B...........W.......",
    ".B........B...........RR.......",
    "RBB......BBB..........WW.BB....",
    ".BBBBBB...BBBBBB......RRRBBB...",
    "..BBBBBBR..BBBBBBRRRRRRRRRRRR..",
    "..BBBBBB...BBBBBB.....RRRRRRRR.",
    "...B..B.....B..B.....YYYYYYYYYY",
    "..B....B...B....B....Y........Y",
};
// One holly and berries tile, 8 wide, repeats seamlessly
const char* const ART_HOLLY[8] = {
    "..G.....",
    ".GGG.RR.",
    "GGGGGRR.",
    ".GGG....",
    "..G.....",
    "........",
    "........",
    "........",
};

uint8_t       animKind = 0;
uint8_t       lastAnimKind = 255;   // so the same animation is not picked twice running
unsigned long animStartMs = 0;
unsigned long animLastMs = 0;
uint16_t      animStep = 0;         // frames drawn so far

#define FLAKES 16
struct Flake { int8_t x; int8_t y; uint8_t speed; uint8_t cnt; };  // speed = frames per row
Flake flakes[FLAKES];

uint8_t twLevel[256];  // twinkle: brightness of each matrix pixel (0 = off)
uint8_t twHue[256];    // twinkle: its colour on the wheel

uint8_t fwState = 0;   // fireworks: 0 rocket rising, 1 burst, 2 pause
int8_t  fwX = 16, fwY = 7, fwTop = 2;
uint8_t fwAge = 0, fwHue = 0;
const int8_t FW_DX[12] = { 4, 3, 2, 0, -2, -3, -4, -3, -2, 0, 2, 3 };    // burst directions
const int8_t FW_DY[12] = { 0, 2, 3, 3, 3, 2, 0, -2, -3, -3, -3, -2 };    // (an ellipse, wider than tall)

// Colour for a letter in the pictures (0 = leave the pixel off)
uint16_t artColor(char ch, uint16_t step, int col)
{
    switch (ch)
    {
        case 'R': return matrix.Color(200, 0, 0);
        case 'G': return matrix.Color(0, 110, 0);
        case 'W': return matrix.Color(90, 90, 110);
        case 'Y': return matrix.Color(200, 150, 0);
        case 'B': return matrix.Color(80, 30, 0);
        case 'U': return matrix.Color(0, 50, 200);
        case 'O': return matrix.Color(200, 70, 0);
        case '*':  // the star twinkles
        {
            const uint8_t s = (step / 3) % 4;
            return (s == 0) ? matrix.Color(255, 255, 200) : (s == 2) ? matrix.Color(120, 90, 0) : matrix.Color(220, 170, 0);
        }
        case 'o':  // baubles take turns to change colour
        {
            const uint8_t s = ((step / 6) + col) % 3;
            return (s == 0) ? matrix.Color(220, 0, 0) : (s == 1) ? matrix.Color(0, 50, 220) : matrix.Color(220, 170, 0);
        }
    }
    return 0;
}

// Draw a picture w pixels wide. As a sprite (tile false) its left edge is at
// column xOff; as a tile (true) it repeats and xOff says how far it has drifted
// left. yOff moves it down. Pixels outside the matrix are clipped.
void drawArt(const char* const* rows, int w, int xOff, int yOff, bool tile)
{
    for (int r = 0; r < 8; r++)
    {
        const char* s = rows[r];
        for (int c = 0; c < matrix.width(); c++)
        {
            const int sc = tile ? ((c + xOff) % w) : (c - xOff);
            if (sc < 0 || sc >= w) continue;
            const uint16_t col = artColor(s[sc], animStep, c);
            if (col) matrix.drawPixel(c, r + yOff, col);
        }
    }
}

// A colour from the wheel at the given brightness (0-255), as a matrix colour
uint16_t wheelColor(uint8_t hue, uint8_t level)
{
    const uint32_t c = Stick.Wheel(hue);
    return matrix.Color((Stick.Red(c) * level) >> 8, (Stick.Green(c) * level) >> 8, (Stick.Blue(c) * level) >> 8);
}

void newRocket()
{
    fwState = 0;
    fwX = random(4, 28);
    fwY = 7;
    fwTop = random(1, 4);
    fwHue = random(256);
}

// Pick a random animation (never the same one twice in a row) and set it up
void startAnimation()
{
    uint8_t k;
    do { k = random(ANIM_COUNT); } while (k == lastAnimKind);
    animKind = lastAnimKind = k;
    animStartMs = millis();
    animLastMs = animStartMs - 1000;  // draw the first frame straight away
    animStep = 0;

    if (k == ANIM_SNOW)
    {
        for (int i = 0; i < FLAKES; i++)
        {
            flakes[i].x = random(32);
            flakes[i].y = random(-8, 8);   // negative = not on the matrix yet
            flakes[i].speed = random(2, 5);
            flakes[i].cnt = 0;
        }
    }
    else if (k == ANIM_TWINKLE)
    {
        memset(twLevel, 0, sizeof(twLevel));
    }
    else if (k == ANIM_FIREWORKS)
    {
        newRocket();
    }
    snprintf(shownText, sizeof(shownText), "[animation: %s]", ANIM_NAMES[k]);
}

// End of a pass (the text has scrolled off, or the animation has finished):
// choose what comes next and start it, with the next text colour
void finishPass()
{
    x = matrix.width();
    advanceShownText();  // the message, the time, days to Xmas or an animation
    if (++pass >= 4) pass = 0;
    matrix.setTextColor(colors[pass]);
}

// Draw the next frame of the running animation when its time is up
void animationUpdate()
{
    const unsigned long now = millis();
    if (now - animLastMs < ANIM_INTERVAL_MS[animKind]) return;
    animLastMs = now;

    bool done = (animKind != ANIM_SLEIGH) && (now - animStartMs >= ANIM_MS);
    matrix.fillScreen(0);

    switch (animKind)
    {
        case ANIM_LINEUP:
            drawArt(ART_LINEUP, 32, 0, 0, false);
            break;

        case ANIM_SLEIGH:
        {
            const int xo = matrix.width() - (int)animStep;   // drives in from the right
            drawArt(((animStep / 2) % 2 == 0) ? ART_SLEIGH_A : ART_SLEIGH_B, SLEIGH_W, xo, 0, false);
            if (xo < -SLEIGH_W || now - animStartMs > 2 * ANIM_MS) done = true;  // across and gone
            break;
        }

        case ANIM_GARLAND:
        {
            const int off = animStep % 8;                    // drifts left
            drawArt(ART_HOLLY, 8, off, 1, true);
            for (int k = 0; k < 3; k++)                      // white sparkles on the leaves
            {
                const int c = random(matrix.width());
                const int r = random(7);
                if (ART_HOLLY[r][(c + off) % 8] == 'G') matrix.drawPixel(c, r + 1, matrix.Color(200, 200, 220));
            }
            break;
        }

        case ANIM_SNOW:
            for (int i = 0; i < FLAKES; i++)
            {
                Flake &f = flakes[i];
                if (++f.cnt >= f.speed)
                {
                    f.cnt = 0;
                    f.y++;
                    if (random(4) == 0) f.x = (f.x + random(-1, 2) + 32) & 31;  // drifts sideways a little
                }
                if (f.y > 7)  // reached the bottom: start a new flake at the top
                {
                    f.y = 0;
                    f.x = random(32);
                    f.speed = random(2, 5);
                }
                if (f.y >= 0)  // quicker flakes are brighter, slower ones further away
                {
                    const uint8_t v = (f.speed == 2) ? 160 : (f.speed == 3) ? 90 : 50;
                    matrix.drawPixel(f.x, f.y, matrix.Color(v, v, v + 20));
                }
            }
            break;

        case ANIM_TWINKLE:
            for (int i = 0; i < 4; i++)  // light a few new random pixels
            {
                const int p = random(256);
                twLevel[p] = 200;
                twHue[p] = random(256);
            }
            for (int p = 0; p < 256; p++)
            {
                if (twLevel[p] == 0) continue;
                matrix.drawPixel(p % 32, p / 32, wheelColor(twHue[p], twLevel[p]));
                twLevel[p] = (twLevel[p] > 20) ? (twLevel[p] * 3 / 4) : 0;  // fade out
            }
            break;

        case ANIM_FIREWORKS:
            if (fwState == 0)  // rocket rising
            {
                matrix.drawPixel(fwX, fwY, matrix.Color(255, 220, 150));
                matrix.drawPixel(fwX, fwY + 1, matrix.Color(90, 50, 10));
                if (fwY <= fwTop) { fwState = 1; fwAge = 0; } else fwY--;
            }
            else if (fwState == 1)  // burst, spreading and fading
            {
                fwAge++;
                const uint8_t level = 255 - fwAge * 34;
                for (int i = 0; i < 12; i++)
                {
                    const int px = fwX + (FW_DX[i] * fwAge) / 4;
                    const int py = fwY + (FW_DY[i] * fwAge) / 4 + (fwAge * fwAge) / 24;  // sinks a little
                    matrix.drawPixel(px, py, wheelColor(fwHue + i * 4, level));
                }
                if (fwAge >= 7) { fwState = 2; fwAge = 0; }
            }
            else  // short pause, then the next rocket
            {
                if (++fwAge >= 4) newRocket();
            }
            break;
    }

    showMatrix();
    animStep++;
    if (done) finishPass();
}

// Update the matrix function
    void MatrixUpdate(unsigned long mInterval)
    {
        if (shownPhase == PHASE_ANIM)   // an animation, not scrolling text
        {
            animationUpdate();
            return;
        }

        if((millis() - mlastUpdate) > mInterval) // time to update, milliseconds between updates
        {
            mlastUpdate = millis();
            
            //Update the message
            matrix.fillScreen(0);
            matrix.setCursor(x, 0);
            matrix.print(shownText);

            // Restart once the whole text has scrolled off the left edge.
            // (Previously a hard-coded -36, tuned by hand for the old text.)
            if(--x < -(int)messageWidth) {
               // next pass: the message, the time, days to Xmas or an animation,
               // and the next text colour
               finishPass();
            }
  
        // UPDATE THE NEOPIXEL MATRIX (power-limited)
        showMatrix();
            
        }
    }
            

// Replace the scrolling text. Only printable ASCII is kept (the matrix font has
// nothing else), spaces at both ends are trimmed and the length is capped at
// MESSAGE_MAX. An empty result restores the default. The scroll restarts from
// the right-hand edge.
void setMessage(String text)
{
    text.trim();
    char buf[MESSAGE_MAX + 1];
    size_t n = 0;
    for (size_t i = 0; i < text.length() && n < MESSAGE_MAX; i++)
    {
        const char c = text[i];
        if (c >= 0x20 && c <= 0x7E) buf[n++] = c;
    }
    while (n > 0 && buf[n - 1] == ' ') n--;  // characters dropped above may have left a trailing space
    buf[n] = '\0';

    // Empty text, or text identical to today's default, means "use the default"
    // (so it keeps following the date); anything else is the user's own text.
    messageCustom = (n > 0) && strcmp(buf, seasonalDefault()) != 0;
    if (messageCustom) strcpy(message, buf);
    refreshDefaultMessage();
    restartShownText();
}

// Dusk-to-night schedule ////////////////////////////////////////////////////
// The lights come on at sunset plus an offset (by default 1 hour BEFORE sunset)
// and go off at a set time at night (by default 01:00). The clock comes from NTP
// once WiFi is up (see serviceWiFi()); sunset is worked out here from
// SITE_LATITUDE / SITE_LONGITUDE in secrets.h, so no web service is needed.
// While the lights are off the strip and matrix are blank, but WiFi, OTA and the
// web page carry on. If the clock has not been set (e.g. no WiFi since boot) the
// lights stay ON. The web page can override the schedule and change the two
// times; those changes are kept in RAM only, so a restart returns to the
// defaults below with the schedule active.
#define SCHED_TZ                    TZ_Europe_London  // time zone (handles daylight saving)
#define SCHED_DEFAULT_ON_OFFSET_MIN (-60)  // minutes after sunset to turn on (negative = before)
#define SCHED_DEFAULT_OFF_MIN       60     // turn off at this many minutes after local midnight (60 = 01:00)
#define SCHED_MODE_SCHEDULE 0
#define SCHED_MODE_ON       1
#define SCHED_MODE_OFF      2

int  schedMode         = SCHED_MODE_SCHEDULE;
int  schedOnOffsetMin  = SCHED_DEFAULT_ON_OFFSET_MIN;
int  schedOffMin       = SCHED_DEFAULT_OFF_MIN;
bool lightsOn          = true;  // are the strip and matrix running (true) or blank (false)?

// Has the clock been set by NTP? (Anything after Nov 2023 means yes.)
bool clockIsSet()
{
    return time(nullptr) > 1700000000L;
}

// Whole days from the given local date to the next 25 December (0 on the day itself)
int daysToXmas(const struct tm &today)
{
    struct tm a = today;       // work at noon so a daylight-saving change cannot shift the count
    a.tm_hour = 12; a.tm_min = 0; a.tm_sec = 0; a.tm_isdst = -1;
    struct tm b = a;
    b.tm_mon = 11; b.tm_mday = 25; b.tm_isdst = -1;
    const time_t ta = mktime(&a);
    time_t tb = mktime(&b);
    if (tb < ta)               // 25 December has already passed this year: count to next year's
    {
        b.tm_year += 1; b.tm_isdst = -1;
        tb = mktime(&b);
    }
    return (int)((tb - ta + 43200) / 86400);
}

// Is it January (by the sign's own clock)? False while the clock is not set.
bool inJanuary()
{
    if (!clockIsSet()) return false;
    const time_t now = time(nullptr);
    struct tm l;
    localtime_r(&now, &l);
    return l.tm_mon == 0;
}

// The default text for today's date: "Happy New Year!" during January (from
// midnight on 1 January), "Merry Xmas!" otherwise, and also while the clock is
// not set yet. Text typed on the web page is never replaced by this.
const char* seasonalDefault()
{
    return inJanuary() ? NEW_YEAR_MESSAGE : DEFAULT_MESSAGE;
}

// Bring the default text up to date. Called at the start of every pass, so the
// change shows up within one scroll after midnight.
void refreshDefaultMessage()
{
    if (!messageCustom) strcpy(message, seasonalDefault());
}

// Choose what to show next. Normally the message. The rotation is message ->
// time -> days to Xmas -> animation -> message..., where the time and days steps
// need their box ticked and the clock set (and the days step is skipped in
// January, when "358 days to Xmas" would be silly), and the animation step needs its box
// ticked. Steps that are not enabled are skipped.
void advanceShownText()
{
    const bool clockSteps = showClockMsg && clockIsSet();
    uint8_t p = shownPhase;
    for (int i = 0; i < 4; i++)  // the message is always allowed, so this ends on it at worst
    {
        p = (p + 1) % 4;
        if (p == PHASE_TEXT) break;
        if (p == PHASE_TIME && clockSteps) break;
        if (p == PHASE_DAYS && clockSteps && !inJanuary()) break;  // no countdown to next Christmas in January
        if (p == PHASE_ANIM && showAnimations) break;
    }
    shownPhase = p;

    if (shownPhase == PHASE_ANIM)
    {
        startAnimation();   // also sets shownText to a description, for /shown
        return;
    }

    if (shownPhase == PHASE_TEXT)
    {
        refreshDefaultMessage();
        strcpy(shownText, message);
    }
    else
    {
        const time_t now = time(nullptr);
        struct tm l;
        localtime_r(&now, &l);
        if (shownPhase == PHASE_TIME)
        {
            snprintf(shownText, sizeof(shownText), "%02d:%02d", l.tm_hour, l.tm_min);  // 24-hour
        }
        else
        {
            const int d = daysToXmas(l);
            if (d == 0)      snprintf(shownText, sizeof(shownText), "Xmas Day!");
            else if (d == 1) snprintf(shownText, sizeof(shownText), "1 day to Xmas");
            else             snprintf(shownText, sizeof(shownText), "%d days to Xmas", d);
        }
    }
    measureShown();
}

// Go back to the message and restart the scroll from the right-hand edge
void restartShownText()
{
    shownPhase = PHASE_TEXT;
    refreshDefaultMessage();
    strcpy(shownText, message);
    measureShown();
    x = matrix.width();
}

// Sunset, in minutes after 00:00 UTC, for a day of the year and a position.
// NOAA's general solar calculation, good to about a minute or two. The sun is
// treated as set when its centre is 0.833 degrees below the horizon.
double sunsetUtcMinutes(int dayOfYear, double latDeg, double lonDeg)
{
    const double pi  = 3.14159265358979;
    const double rad = pi / 180.0;
    const double g   = 2.0 * pi / 365.0 * (dayOfYear - 1);  // fractional year, radians
    const double eqTime = 229.18 * (0.000075 + 0.001868 * cos(g) - 0.032077 * sin(g)
                                    - 0.014615 * cos(2 * g) - 0.040849 * sin(2 * g));
    const double decl = 0.006918 - 0.399912 * cos(g) + 0.070257 * sin(g)
                        - 0.006758 * cos(2 * g) + 0.000907 * sin(2 * g)
                        - 0.002697 * cos(3 * g) + 0.00148 * sin(3 * g);
    double c = cos(90.833 * rad) / (cos(latDeg * rad) * cos(decl)) - tan(latDeg * rad) * tan(decl);
    if (c > 1.0)  c = 1.0;   // polar night or midnight sun: clamp rather than fail
    if (c < -1.0) c = -1.0;
    const double haDeg = acos(c) / rad;  // half the day length, in degrees
    return 720.0 - 4.0 * (lonDeg - haDeg) - eqTime;  // (lon + ha would be sunrise)
}

// The "lights on" window that starts on the UTC day beginning at dayStart (a
// multiple of 86400): sunset plus the offset, to the next off time after that.
void scheduleWindow(time_t dayStart, time_t &onT, time_t &offT)
{
    struct tm g;
    gmtime_r(&dayStart, &g);
    const time_t sunset = dayStart + (time_t)(sunsetUtcMinutes(g.tm_yday + 1, SITE_LATITUDE, SITE_LONGITUDE) * 60.0);
    onT = sunset + (time_t)schedOnOffsetMin * 60;

    struct tm l;
    localtime_r(&onT, &l);
    l.tm_hour  = schedOffMin / 60;
    l.tm_min   = schedOffMin % 60;
    l.tm_sec   = 0;
    l.tm_isdst = -1;
    offT = mktime(&l);
    if (offT <= onT)  // that time has already passed on the day the window opens: use the next day
    {
        l.tm_mday += 1;
        l.tm_isdst = -1;
        offT = mktime(&l);
    }
}

// Does the schedule want the lights on at this moment?
bool scheduleSaysOn(time_t now)
{
    const time_t today = now - (now % 86400);  // 00:00 UTC today
    // Today's window, and yesterday's (it may run on past midnight)
    for (int d = 0; d >= -1; d--)
    {
        time_t onT, offT;
        scheduleWindow(today + (time_t)d * 86400, onT, offT);
        if (now >= onT && now < offT) return true;
    }
    return false;
}

// Blank both the matrix and the strip chain
void blankLights()
{
    matrix.fillScreen(0);
    showMatrix();
    Stick.ColorSet(0);
}

// Turn the lights on or off. On a change to "on" the patterns and scroll restart.
// While off, the blank frame is re-sent every 5 s in case a data glitch lit a pixel.
void applyLights(bool want)
{
    static unsigned long lastBlank = 0;
    if (want && !lightsOn)
    {
        lightsOn = true;
        if (patternindex < RAINBOW_CYCLE) patternindex = RAINBOW_CYCLE;
        startPattern(patternindex);
        x = matrix.width();
    }
    else if (!want && lightsOn)
    {
        lightsOn = false;
        blankLights();
        lastBlank = millis();
    }
    else if (!want && (millis() - lastBlank) > 5000)
    {
        blankLights();
        lastBlank = millis();
    }
}

// Decide once a second (or at once if force is true) whether the lights should be on
void updateSchedule(bool force = false)
{
    static unsigned long lastCheck = 0;
    if (!force && (millis() - lastCheck) < 1000) return;
    lastCheck = millis();

    bool want;
    if (schedMode == SCHED_MODE_ON)        want = true;
    else if (schedMode == SCHED_MODE_OFF)  want = false;
    else if (!clockIsSet())                want = true;   // clock unknown: stay on
    else                                   want = scheduleSaysOn(time(nullptr));
    applyLights(want);
}

// Status web page ///////////////////////////////////////////////////////////
// Live readings, served from http://xmas8266.local/ (or the sign's IP): the
// firmware's current estimates, brightness, the pot's raw reading, the limiter
// state, and a box to compare the estimate with a meter reading. It also has a
// box to change the scrolling text and a dropdown to choose the strip pattern.
// There is no password: anyone on your WiFi can view it, press "Reset peak",
// change the text and change the pattern.
#define D1_MINI_MA 80  // typical D1 Mini current, added to the LED estimate on the page

ESP8266WebServer server(80);
const char* const PATTERN_NAMES[] = { "none", "rainbow cycle", "theater chase", "color wipe", "scanner", "fade" };

const char STATUS_PAGE[] PROGMEM = R"rawliteral(<!DOCTYPE html>
<html><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>xmas8266</title>
<style>
body{font-family:system-ui,sans-serif;margin:1rem;max-width:34rem;background:#10151c;color:#e8edf2}
h1{font-size:1.2rem;margin:0 0 .6rem}
table{border-collapse:collapse;width:100%}
td{padding:.3rem .2rem;border-bottom:1px solid #263040}
td:last-child{text-align:right;font-variant-numeric:tabular-nums}
.big td{font-size:1.15rem}
.bar{height:.6rem;background:#263040;border-radius:.3rem;overflow:hidden;margin:.2rem 0 .8rem}
.bar div{height:100%;background:#3fb6a8;width:0}
.warn{color:#ffb347;font-weight:600}
input{width:5rem;font-size:1rem;padding:.2rem}
button{font-size:.9rem;padding:.25rem .6rem}
.small{color:#8a97a8;font-size:.85rem;margin-top:.8rem}
</style></head><body>
<h1>xmas8266 <span id="st" class="small"></span></h1>
<canvas id="disp" width="320" height="80" style="width:100%;display:block;background:#050608;border-radius:.4rem"></canvas>
<div class="small" style="margin-top:.3rem">A copy of the matrix as it is right now, refreshed four times a second.</div>
<h1 style="margin-top:1rem">Schedule</h1>
<div id="schst" class="small">&hellip;</div>
<table>
<tr><td>Lights</td><td><select id="schmode" style="font-size:1rem;padding:.3rem">
<option value="schedule">Follow the schedule</option>
<option value="on">Always on</option>
<option value="off">Always off</option>
</select></td></tr>
<tr><td>Turn on (minutes after sunset; negative = before)</td><td><input id="schoff" type="number" min="-300" max="300" step="5"></td></tr>
<tr><td>Turn off at</td><td><input id="schtime" type="time" style="width:auto"></td></tr>
</table>
<div style="margin-top:.4rem"><button id="schset">Apply</button> <span id="schmsg" class="small"></span></div>
<div class="small">With the schedule on, the sign lights at dusk and blanks at night by itself. If its clock is not set (no WiFi since power-up) the lights stay on. These settings return to their defaults whenever the sign restarts.</div>
<h1 style="margin-top:1rem">Pattern</h1>
<div style="margin-bottom:.4rem">Now running: <b id="pat"></b></div>
<div><select id="patsel" style="width:100%;font-size:1rem;padding:.3rem">
<option value="auto">Auto cycle (all patterns in turn)</option>
<option value="1">Rainbow cycle</option>
<option value="2">Theater chase</option>
<option value="3">Color wipe</option>
<option value="4">Scanner</option>
<option value="5">Fade</option>
</select> <span id="patst" class="small"></span></div>
<div class="small">Pick one pattern to repeat it with fresh colours each time, or Auto cycle to go through all five. The sign starts on Auto cycle whenever it restarts.</div>
<h1 style="margin-top:1rem">Scrolling text</h1>
<div><input id="msg" type="text" maxlength="30" style="width:100%;box-sizing:border-box" placeholder="Merry Xmas!"></div>
<div style="margin-top:.4rem"><button id="msgset">Set text</button> <span id="msgst" class="small"></span></div>
<div style="margin-top:.5rem"><label><input id="clockmsg" type="checkbox" style="width:auto"> Also show the time and the days to Xmas, in turn with the text</label> <span id="clkst" class="small"></span></div>
<div class="small">With the box ticked, each pass of the scroll shows your text, then the time (24-hour, hours and minutes), then the days to Xmas. It needs the sign's clock to be set. The box is cleared whenever the sign restarts.</div>
<div style="margin-top:.5rem"><label><input id="animbox" type="checkbox" style="width:auto"> Also add a random animation at the end of the rotation</label> <span id="animst" class="small"></span></div>
<div class="small">With this box ticked, after the text (and the time and days to Xmas, if ticked) the matrix plays one of six animations for about 10 seconds, chosen at random, then starts the rotation again: a festive line-up, Santa's sleigh, a holly garland, snowfall, twinkling lights or fireworks. The box is cleared whenever the sign restarts.</div>
<div class="small">Up to 30 characters, ordinary keyboard characters only. Setting it restarts the scroll. The sign goes back to its default text whenever it restarts: "Merry Xmas!", changing by itself to "Happy New Year!" from midnight on 1 January for the rest of January. Leave the box empty and press Set to restore the default.</div>
<h1 style="margin-top:1rem">Status</h1>
<div>Brightness <span id="br"></span> / 255 (pot reading <span id="pot"></span> / 1023)</div>
<div class="bar"><div id="brbar"></div></div>
<table>
<tr><td>Uptime / WiFi / free memory</td><td><span id="up"></span> &middot; <span id="rssi"></span> dBm &middot; <span id="heap"></span> B</td></tr>
</table>
<h1 style="margin-top:1rem">Power (estimates)</h1>
<table class="big">
<tr><td>Matrix (estimate)</td><td><span id="mx"></span> mA</td></tr>
<tr><td>Strip chain (estimate)</td><td><span id="sx"></span> mA</td></tr>
<tr><td>LEDs total</td><td><span id="lt"></span> mA</td></tr>
<tr><td>+ D1 Mini (typical)</td><td><span id="d1"></span> mA</td></tr>
<tr><td><b>Board total (estimate)</b></td><td><b><span id="tt"></span> mA</b></td></tr>
</table>
<div class="small">LED budget <span id="bud"></span> mA, per device <span id="dev"></span> mA.</div>
<div class="bar"><div id="ttbar"></div></div>
<table>
<tr><td>Limiter</td><td id="lim"></td></tr>
<tr><td>Peak LED estimate since reset</td><td><span id="pk"></span> mA <button id="rp">Reset peak</button></td></tr>
</table>
<h1 style="margin-top:1rem">Compare with a meter</h1>
<div>Supply reading <input id="meter" type="number" step="0.01" min="0" placeholder="A"> A
 &rarr; meter &divide; estimate = <b id="ratio">&ndash;</b></div>
<div class="small">Read the bench supply at the moment you look here. The estimate counts all 110 strip pixels even if some are unplugged. Note the pot position and send both numbers.</div>
<script>
const $=id=>document.getElementById(id);
let last=null;
function show(d){
 last=d;
 $('br').textContent=d.brightness;$('pot').textContent=d.pot_raw;$('brbar').style.width=(d.brightness*100/255)+'%';
 $('mx').textContent=d.matrix_ma;$('sx').textContent=d.strip_ma;$('lt').textContent=d.led_ma;
 $('d1').textContent=d.d1_ma;$('tt').textContent=d.led_ma+d.d1_ma;
 $('bud').textContent=d.budget_ma;$('dev').textContent=d.device_max_ma;
 $('ttbar').style.width=Math.min(100,d.led_ma*100/d.budget_ma)+'%';
 const l=[];if(d.matrix_limited)l.push('matrix');if(d.strip_limited)l.push('strip');
 $('lim').textContent=l.length?'LIMITING: '+l.join(', '):'not limiting';$('lim').className=l.length?'warn':'';
 $('pk').textContent=d.peak_ma;$('pat').textContent=d.pattern;
 $('up').textContent=Math.floor(d.uptime_s/3600)+'h '+Math.floor(d.uptime_s/60)%60+'m '+d.uptime_s%60+'s';
 $('rssi').textContent=d.rssi;$('heap').textContent=d.heap;
 ratio();
}
function ratio(){
 const m=parseFloat($('meter').value);
 if(last&&m>0){$('ratio').textContent=(m*1000/(last.led_ma+last.d1_ma)).toFixed(2);}else{$('ratio').textContent='\u2013';}
}
async function tick(){
 try{const r=await fetch('/status',{cache:'no-store'});show(await r.json());$('st').textContent='live';}
 catch(e){$('st').textContent='offline';}
}
const DISP_MS=250;
async function disp(){
 try{
  const r=await fetch('/display',{cache:'no-store'});
  const b=new Uint8Array(await r.arrayBuffer());
  if(b.length!==768)return;
  const c=$('disp').getContext('2d');
  c.shadowBlur=0;c.fillStyle='#050608';c.fillRect(0,0,320,80);
  for(let i=0;i<256;i++){
   const x=i%32,y=(i/32)|0,R=b[i*3],G=b[i*3+1],B=b[i*3+2],on=(R|G|B)>0;
   const col=on?'rgb('+R+','+G+','+B+')':'#14181f';
   c.shadowBlur=on?6:0;c.shadowColor=col;c.fillStyle=col;
   c.beginPath();c.arc(x*10+5,y*10+5,4,0,6.2832);c.fill();
  }
 }catch(e){}
}
$('meter').addEventListener('input',ratio);
$('rp').addEventListener('click',()=>fetch('/resetpeak',{method:'POST'}).then(tick));
async function loadMsg(){
 try{$('msg').value=await(await fetch('/message',{cache:'no-store'})).text();}catch(e){}
}
async function setMsg(){
 $('msgst').textContent='sending...';
 try{
  const r=await fetch('/message',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:'text='+encodeURIComponent($('msg').value)});
  $('msg').value=await r.text();$('msgst').textContent=r.ok?'set':'failed';
 }catch(e){$('msgst').textContent='failed';}
}
async function loadClk(){
 try{$('clockmsg').checked=((await(await fetch('/clockmsg',{cache:'no-store'})).text()).trim()==='1');}catch(e){}
}
async function setClk(){
 $('clkst').textContent='sending...';
 try{
  const r=await fetch('/clockmsg',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:'on='+($('clockmsg').checked?'1':'0')});
  const t=(await r.text()).trim();
  if(r.ok){$('clockmsg').checked=(t==='1');$('clkst').textContent='set';}else{$('clkst').textContent='failed';}
 }catch(e){$('clkst').textContent='failed';}
}
$('clockmsg').addEventListener('change',setClk);
async function loadAnim(){
 try{$('animbox').checked=((await(await fetch('/animations',{cache:'no-store'})).text()).trim()==='1');}catch(e){}
}
async function setAnim(){
 $('animst').textContent='sending...';
 try{
  const r=await fetch('/animations',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:'on='+($('animbox').checked?'1':'0')});
  const t=(await r.text()).trim();
  if(r.ok){$('animbox').checked=(t==='1');$('animst').textContent='set';}else{$('animst').textContent='failed';}
 }catch(e){$('animst').textContent='failed';}
}
$('animbox').addEventListener('change',setAnim);
$('msgset').addEventListener('click',setMsg);
$('msg').addEventListener('keydown',e=>{if(e.key==='Enter')setMsg();});
async function loadPat(){
 try{$('patsel').value=(await(await fetch('/pattern',{cache:'no-store'})).text()).trim();}catch(e){}
}
async function setPat(){
 $('patst').textContent='sending...';
 try{
  const r=await fetch('/pattern',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:'mode='+encodeURIComponent($('patsel').value)});
  const t=(await r.text()).trim();
  if(r.ok){$('patsel').value=t;$('patst').textContent='set';}else{$('patst').textContent='failed';}
 }catch(e){$('patst').textContent='failed';}
}
$('patsel').addEventListener('change',setPat);
function schShow(d,fill){
 $('schst').textContent=d.clock_set
  ?('Clock '+d.time+' | sunset '+d.sunset+' | lights on '+d.on+' to '+d.off+' | lights are '+(d.lights?'ON':'OFF'))
  :'Clock not set yet, so the lights stay on until the time is known.';
 if(fill){$('schmode').value=d.mode;$('schoff').value=d.offset;$('schtime').value=d.off_at;}
}
async function schLoad(fill){
 try{schShow(await(await fetch('/schedule',{cache:'no-store'})).json(),fill);}catch(e){}
}
async function schSet(){
 $('schmsg').textContent='sending...';
 try{
  const body='mode='+encodeURIComponent($('schmode').value)+'&offset='+encodeURIComponent($('schoff').value)+'&off='+encodeURIComponent($('schtime').value);
  const r=await fetch('/schedule',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:body});
  if(r.ok){schShow(await r.json(),true);$('schmsg').textContent='applied';}else{$('schmsg').textContent='failed: '+(await r.text());}
 }catch(e){$('schmsg').textContent='failed';}
}
$('schset').addEventListener('click',schSet);
loadMsg();loadClk();loadAnim();loadPat();schLoad(true);setInterval(()=>schLoad(false),5000);tick();setInterval(tick,1000);disp();setInterval(disp,DISP_MS);
</script></body></html>)rawliteral";

// GET /display returns a snapshot of the matrix: 768 bytes, 3 per pixel (red,
// green, blue), row by row from the top left (x runs 0-31 along each of the 8
// rows). The colours are the ones the program drew, before the brightness pot
// is applied (the power limiter's dimming, if any, is still in them).
void handleDisplay()
{
    uint8_t buf[32 * 8 * 3];
    for (int y = 0; y < 8; y++)
    {
        for (int x = 0; x < 32; x++)
        {
            // The matrix is wired in columns, zigzag: even columns run down, odd columns run up
            const uint16_t idx = x * 8 + ((x & 1) ? (7 - y) : y);
            const uint32_t c = matrix.getPixelColor(idx);
            const int o = (y * 32 + x) * 3;
            buf[o]     = (c >> 16) & 0xFF;
            buf[o + 1] = (c >> 8) & 0xFF;
            buf[o + 2] = c & 0xFF;
        }
    }
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/octet-stream", buf, sizeof(buf));
}

void handleRoot()
{
    server.sendHeader("Cache-Control", "no-store");
    server.send_P(200, "text/html", STATUS_PAGE);
}

void handleStatus()
{
    char buf[480];
    const unsigned patternIndex = (unsigned)Stick.ActivePattern;
    const char* patternName = (patternIndex < 6) ? PATTERN_NAMES[patternIndex] : "?";
    snprintf(buf, sizeof(buf),
        "{\"matrix_ma\":%u,\"strip_ma\":%u,\"led_ma\":%u,\"idle_ma\":%u,\"d1_ma\":%u,"
        "\"budget_ma\":%u,\"device_max_ma\":%u,\"peak_ma\":%u,"
        "\"matrix_limited\":%s,\"strip_limited\":%s,"
        "\"brightness\":%u,\"pot_raw\":%d,\"pattern\":\"%s\","
        "\"uptime_s\":%lu,\"rssi\":%d,\"heap\":%u}",
        (unsigned)matrixMa, (unsigned)stripMa, (unsigned)(matrixMa + stripMa),
        (unsigned)((matrix.numPixels() + Stick.numPixels()) * MA_IDLE_PER_PIXEL), (unsigned)D1_MINI_MA,
        (unsigned)LED_BUDGET_MA, (unsigned)DEVICE_MAX_MA, (unsigned)peakMa,
        matrixLimited ? "true" : "false", stripLimited ? "true" : "false",
        (unsigned)appliedBrightness, sensorValue, patternName,
        (unsigned long)(millis() / 1000UL), (int)WiFi.RSSI(), (unsigned)ESP.getFreeHeap());
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", buf);
}

void handleResetPeak()
{
    peakMa = 0;
    server.send(204, "text/plain", "");
}

// GET /message returns the current scrolling text as plain text
void handleMessageGet()
{
    refreshDefaultMessage();
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "text/plain", message);
}

// POST /message with a form field "text" sets it, and returns the text as
// actually accepted (after filtering, trimming and the length cap)
void handleMessagePost()
{
    if (!server.hasArg("text"))
    {
        server.send(400, "text/plain", "missing text");
        return;
    }
    setMessage(server.arg("text"));
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "text/plain", message);
}

// GET /clockmsg returns "1" if the time and days-to-Xmas rotation is on, else "0"
void handleClockMsgGet()
{
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "text/plain", showClockMsg ? "1" : "0");
}

// POST /clockmsg with a form field "on" ("1" or "0") turns the rotation on or off
// and returns the new state. The scroll restarts on the message either way.
void handleClockMsgPost()
{
    String v = server.arg("on");
    v.trim();
    if (v != "1" && v != "0")
    {
        server.send(400, "text/plain", "on must be 1 or 0");
        return;
    }
    showClockMsg = (v == "1");
    restartShownText();
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "text/plain", showClockMsg ? "1" : "0");
}

// GET /animations returns "1" if a random animation is added to the rotation, else "0"
void handleAnimationsGet()
{
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "text/plain", showAnimations ? "1" : "0");
}

// POST /animations with a form field "on" ("1" or "0") turns the animations on or
// off and returns the new state. The scroll restarts on the message either way.
void handleAnimationsPost()
{
    String v = server.arg("on");
    v.trim();
    if (v != "1" && v != "0")
    {
        server.send(400, "text/plain", "on must be 1 or 0");
        return;
    }
    showAnimations = (v == "1");
    restartShownText();
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "text/plain", showAnimations ? "1" : "0");
}

// GET /shown returns, as plain text, what is on the matrix right now (the scrolling
// text, or "[animation: name]")
void handleShownGet()
{
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "text/plain", shownText);
}

// The pattern mode as the page's dropdown values: "auto" or "1".."5"
String patternModeText()
{
    return (patternMode == 0) ? String("auto") : String(patternMode);
}

// GET /pattern returns the current mode as plain text ("auto" or 1..5)
void handlePatternGet()
{
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "text/plain", patternModeText());
}

// POST /pattern with a form field "mode" ("auto" or 1..5) sets it and returns the
// mode as accepted. A chosen pattern starts straight away; "auto" lets the
// running pattern finish, then the rotation carries on. Anything else is
// rejected and nothing changes.
void handlePatternPost()
{
    String m = server.arg("mode");
    m.trim();
    int mode = -1;
    if (m == "auto") mode = 0;
    else if (m.length() == 1 && m[0] >= '1' && m[0] <= '5') mode = m[0] - '0';

    if (mode < 0)
    {
        server.send(400, "text/plain", "mode must be auto or 1 to 5");
        return;
    }
    patternMode = mode;
    if (mode > 0)
    {
        patternindex = mode;
        startPattern(mode);
    }
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "text/plain", patternModeText());
}

// "HH:MM" in local time for an epoch time
String hhmm(time_t t)
{
    struct tm l;
    localtime_r(&t, &l);
    char b[8];
    snprintf(b, sizeof(b), "%02d:%02d", l.tm_hour, l.tm_min);
    return String(b);
}

// The schedule state as JSON, for GET /schedule and the reply to POST /schedule
String scheduleJson()
{
    const char* modeName = (schedMode == SCHED_MODE_ON) ? "on" : (schedMode == SCHED_MODE_OFF) ? "off" : "schedule";
    const bool set = clockIsSet();
    String nowS = "--:--", sunS = "--:--", onS = "--:--", offS = "--:--";
    if (set)
    {
        const time_t now = time(nullptr);
        const time_t today = now - (now % 86400);
        nowS = hhmm(now);
        // Today's sunset
        struct tm g;
        gmtime_r(&today, &g);
        sunS = hhmm(today + (time_t)(sunsetUtcMinutes(g.tm_yday + 1, SITE_LATITUDE, SITE_LONGITUDE) * 60.0));
        // The window that is open now, or else the next one to open
        for (int d = -1; d <= 1; d++)
        {
            time_t onT, offT;
            scheduleWindow(today + (time_t)d * 86400, onT, offT);
            if (offT > now) { onS = hhmm(onT); offS = hhmm(offT); break; }
        }
    }
    char offAt[8];
    snprintf(offAt, sizeof(offAt), "%02d:%02d", schedOffMin / 60, schedOffMin % 60);
    char buf[300];
    snprintf(buf, sizeof(buf),
        "{\"mode\":\"%s\",\"clock_set\":%s,\"time\":\"%s\",\"sunset\":\"%s\",\"on\":\"%s\",\"off\":\"%s\","
        "\"lights\":%s,\"offset\":%d,\"off_at\":\"%s\"}",
        modeName, set ? "true" : "false", nowS.c_str(), sunS.c_str(), onS.c_str(), offS.c_str(),
        lightsOn ? "true" : "false", schedOnOffsetMin, offAt);
    return String(buf);
}

void handleScheduleGet()
{
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", scheduleJson());
}

// POST /schedule with any of the form fields:
//   mode   = schedule | on | off
//   offset = minutes after sunset to turn on, -300..300 (negative = before)
//   off    = HH:MM local time to turn off
// Everything is checked first; if anything is invalid nothing changes.
void handleSchedulePost()
{
    int newMode = schedMode, newOffset = schedOnOffsetMin, newOffMin = schedOffMin;
    bool any = false;

    if (server.hasArg("mode"))
    {
        String m = server.arg("mode"); m.trim();
        if      (m == "schedule") newMode = SCHED_MODE_SCHEDULE;
        else if (m == "on")       newMode = SCHED_MODE_ON;
        else if (m == "off")      newMode = SCHED_MODE_OFF;
        else { server.send(400, "text/plain", "mode must be schedule, on or off"); return; }
        any = true;
    }
    if (server.hasArg("offset"))
    {
        String s = server.arg("offset"); s.trim();
        bool ok = (s.length() > 0 && s.length() <= 4);
        for (unsigned i = 0; ok && i < s.length(); i++)
            if (!(isdigit(s[i]) || (i == 0 && s[i] == '-' && s.length() > 1))) ok = false;
        if (ok)
        {
            newOffset = s.toInt();
            if (newOffset < -300 || newOffset > 300) ok = false;
        }
        if (!ok) { server.send(400, "text/plain", "offset must be a whole number from -300 to 300"); return; }
        any = true;
    }
    if (server.hasArg("off"))
    {
        String s = server.arg("off"); s.trim();
        bool ok = (s.length() == 5 && s[2] == ':' && isdigit(s[0]) && isdigit(s[1]) && isdigit(s[3]) && isdigit(s[4]));
        int hh = 0, mm = 0;
        if (ok) { hh = s.substring(0, 2).toInt(); mm = s.substring(3, 5).toInt(); ok = (hh < 24 && mm < 60); }
        if (!ok) { server.send(400, "text/plain", "off must be a time like 01:00"); return; }
        newOffMin = hh * 60 + mm;
        any = true;
    }
    if (!any) { server.send(400, "text/plain", "send mode, offset and/or off"); return; }

    schedMode = newMode;
    schedOnOffsetMin = newOffset;
    schedOffMin = newOffMin;
    updateSchedule(true);  // apply at once, so the reply shows the new state
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", scheduleJson());
}

void startWebServer()
{
    server.on("/", HTTP_GET, handleRoot);
    server.on("/status", HTTP_GET, handleStatus);
    server.on("/resetpeak", HTTP_POST, handleResetPeak);
    server.on("/message", HTTP_GET, handleMessageGet);
    server.on("/message", HTTP_POST, handleMessagePost);
    server.on("/clockmsg", HTTP_GET, handleClockMsgGet);
    server.on("/clockmsg", HTTP_POST, handleClockMsgPost);
    server.on("/animations", HTTP_GET, handleAnimationsGet);
    server.on("/animations", HTTP_POST, handleAnimationsPost);
    server.on("/shown", HTTP_GET, handleShownGet);
    server.on("/display", HTTP_GET, handleDisplay);
    server.on("/pattern", HTTP_GET, handlePatternGet);
    server.on("/pattern", HTTP_POST, handlePatternPost);
    server.on("/schedule", HTTP_GET, handleScheduleGet);
    server.on("/schedule", HTTP_POST, handleSchedulePost);
    server.begin();
    MDNS.addService("http", "tcp", 80);  // advertise alongside the OTA service
}

// WiFi / OTA housekeeping ///////////////////////////////////////////////////
#define WIFI_RETRY_MS 30000  // re-issue WiFi.begin() this often while disconnected

bool otaStarted = false;  // ArduinoOTA.begin() has been called
bool wifiWasUp  = false;  // for logging connect/disconnect transitions

void serviceWiFi()
{
    static unsigned long lastAttempt = 0;
    const bool up = (WiFi.status() == WL_CONNECTED);

    if (up && !otaStarted)
    {
        ArduinoOTA.begin();
        startWebServer();
        configTime(SCHED_TZ, "pool.ntp.org", "time.google.com");  // NTP; keeps itself in sync from here
        otaStarted = true;
    }
    if (up != wifiWasUp)
    {
        wifiWasUp = up;
        if (up)
        {
            Serial.println("Ready");
            Serial.print("IP address: ");
            Serial.println(WiFi.localIP());
        }
        else
        {
            Serial.println("WiFi connection lost, retrying");
        }
    }
    if (!up && (millis() - lastAttempt) > WIFI_RETRY_MS)
    {
        lastAttempt = millis();
        WiFi.begin(ssid, password);  // e.g. router was off at boot
    }
    if (otaStarted)
    {
        ArduinoOTA.handle();
        server.handleClient();
    }
}

// Power log ///////////////////////////////////////////////////////////////////
// Every POWER_LOG_MS, print the firmware's current estimate on the serial port
// (115200 baud) so it can be compared with a meter on the supply. The estimate
// covers the LEDs only; add roughly 80 mA for the D1 Mini. Set to 0 to disable.
#define POWER_LOG_MS 5000

void logPower()
{
#if POWER_LOG_MS > 0
    static unsigned long lastLog = 0;
    if ((millis() - lastLog) < POWER_LOG_MS) return;
    lastLog = millis();
    Serial.printf("Power estimate: matrix %u mA, strip %u mA, LEDs %u mA (+~80 mA D1 Mini), brightness %u/255\n",
                  (unsigned)matrixMa, (unsigned)stripMa, (unsigned)(matrixMa + stripMa),
                  (unsigned)appliedBrightness);
#endif
}

// Main loop ///////////////////////////////////////////////////////////////////
void loop()
{
    serviceWiFi();  // start OTA when WiFi is up, retry if it is down, handle OTA

    setstripbright(); // set brightness with pot (rate-limited)

    updateSchedule();  // blank or restart the lights according to the schedule

    if (lightsOn)
    {
        // While the button is held, give the matrix text a random colour.
        // Stick.Wheel() returns 24-bit RGB but the matrix text colour is 16-bit
        // RGB565, so convert (the original passed the 24-bit value straight in,
        // which truncated it to meaningless colours).
        if (digitalRead(D0) == LOW) // Button #1 pressed
        {
            uint32_t c = Stick.Wheel(random(255));
            matrix.setTextColor(matrix.Color(Stick.Red(c), Stick.Green(c), Stick.Blue(c)));
        }

        // Update the strip chain and the matrix
        Stick.Update();
        MatrixUpdate(150);
    }

    logPower();
}
//////////////////////////  END LOOP  //////////////////////

// Give the same brightness to both the strip chain and the matrix
void applyBrightness(uint8_t b) {
  appliedBrightness = b;
  Stick.setBrightness(b);
  matrix.setBrightness(b);
}

// Convert the smoothed ADC value (0-1023, x16) to a 0-255 brightness
uint8_t potBrightness() {
  return (uint8_t)map(adcAverage16, 0, 1023L * 16, 0, 255);
}

// Seed the smoother so the sign starts at the pot's brightness, not at 0
void initBrightness() {
  adcAverage16 = (int32_t)analogRead(analogInPin) * 16;
  applyBrightness(potBrightness());
}

// Set LED strip/matrix brightness from the pot (call every loop; it is rate-limited)
void setstripbright() {
  static unsigned long lastSample = 0;
  if (millis() - lastSample < BRIGHT_SAMPLE_MS) return;
  lastSample = millis();

  sensorValue = analogRead(analogInPin);
  adcAverage16 += ((int32_t)sensorValue * 16 - adcAverage16) / 8;  // smooth

  uint8_t target = potBrightness();
  int diff = (int)target - (int)appliedBrightness;
  // Ignore small wobble, but always allow the pot to reach its end stops
  if (abs(diff) >= BRIGHT_HYSTERESIS || (diff != 0 && (target == 0 || target == 255))) {
    applyBrightness(target);
  }
}

//------------------------------------------------------------
//Completion Routines - get called on completion of a pattern
//------------------------------------------------------------


// Stick Completion Callback
void StickComplete()
{
    if (patternMode == 0)
    {
        // Auto: change to the next pattern, cycling RAINBOW_CYCLE..FADE.
        // (The original "if (patternindex > FADE) ... ++patternindex" let the
        // index reach FADE+1, which matched no case, so Fade ran twice.)
        patternindex = (patternindex % FADE) + 1;
    }
    else
    {
        patternindex = patternMode;  // a pattern was chosen on the web page: repeat it
    }
    startPattern(patternindex);
}

// Start one of the strip patterns (RAINBOW_CYCLE..FADE) with fresh random colours
void startPattern(int index)
{
    switch(index)
    {
        case RAINBOW_CYCLE:
            Stick.RainbowCycle(100, FORWARD);
            break;
        case THEATER_CHASE:
            Stick.TheaterChase(Stick.Wheel(random(255)), Stick.Wheel(random(255)), 100, FORWARD);
            break;
        case COLOR_WIPE:
            Stick.ColorWipe(Stick.Wheel(random(255)), 100, FORWARD);
            break;
        case SCANNER:
             Stick.Scanner(Stick.Wheel(random(255)), 55);
            break;
        case FADE:
        {
            // Pick two colours well apart on the colour wheel (a third to two
            // thirds of the way round), so the fade is always clearly visible.
            // The uint8_t arithmetic wraps round the wheel.
            uint8_t hue = random(255);
            uint8_t hue2 = hue + 85 + random(86);
            // 50 steps each way at 100 ms = 5 s one way; there and back, twice = 20 s.
            Stick.Fade(Stick.Wheel(hue), Stick.Wheel(hue2), 50, 100, 2, FORWARD);
            break;
        }
        default:
            break;
    }

  
    // Random color change for next scan
    // Stick.Color1 = Stick.Wheel(random(255));
}
