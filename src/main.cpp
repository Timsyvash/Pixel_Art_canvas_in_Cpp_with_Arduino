#include <FastLED.h>

#define NUM_ROWS 16
#define NUM_COLS 16
#define NUM_LEDS (NUM_ROWS * NUM_COLS)

#define LED_PIN 7
#define COLOR_ORDER GRB
#define CHIPSET WS2812B
#define BRIGHTNESS 50

CRGB leds[NUM_LEDS];
CRGB bgLeds[NUM_LEDS];

// Піни джойстика
const short pinX = A2;
const short pinY = A3;
const short sw_pin = 10;

// Поточні координати курсора
short posX = 0;
short posY = 0;

// Палітра доступних кольорів для малювання
const CRGB palette[] = {
    CRGB::Red,
    CRGB::Green,
    CRGB::Blue,
    CRGB::Yellow,
    CRGB::Cyan,
    CRGB::Magenta,
    CRGB::Orange,
    CRGB::White};
const uint8_t PALETTE_SIZE = sizeof(palette) / sizeof(palette[0]);
uint8_t colorIndex = 0; // Поточний обраний колір

// Затримки та таймери
unsigned long lastMoveTime = 0;
unsigned long lastColorChangeTime = 0;
unsigned long buttonPressStartTime = 0;

bool buttonWasPressed = false;
bool colorChangedDuringPress = false;

const short moveDelay = 180;
const short colorChangeDelay = 250;

// Переведення X та Y у порядковий індекс з урахуванням змійки (zigzag)
uint16_t XY(uint8_t x, uint8_t y)
{
  uint16_t i;
  if (y & 0x01)
  {
    i = (y * NUM_COLS) + (NUM_COLS - 1 - x);
  }
  else
  {
    i = (y * NUM_COLS) + x;
  }
  return i;
}

// Ітеративний алгоритм заливки замкненої області (BFS)
void floodFill(uint8_t startX, uint8_t startY, CRGB fillColor)
{
  uint16_t startIdx = XY(startX, startY);
  CRGB targetColor = bgLeds[startIdx];

  // Якщо колір під курсором вже збігається з кольором пензля — виходимо
  if (targetColor == fillColor)
    return;

  // Черга позицій (займає 256 байт RAM)
  uint8_t queue[256];
  uint8_t head = 0;
  uint8_t tail = 0;

  // Пакуємо X та Y в один байт: верхні 4 біти — X, нижні 4 біти — Y
  queue[tail++] = (startX << 4) | (startY & 0x0F);
  bgLeds[startIdx] = fillColor;

  const int8_t dx[] = {-1, 1, 0, 0};
  const int8_t dy[] = {0, 0, -1, 1};

  while (head != tail)
  {
    uint8_t curr = queue[head++];
    uint8_t cx = curr >> 4;
    uint8_t cy = curr & 0x0F;

    for (uint8_t i = 0; i < 4; i++)
    {
      int16_t nx = cx + dx[i];
      int16_t ny = cy + dy[i];

      if (nx >= 0 && nx < NUM_COLS && ny >= 0 && ny < NUM_ROWS)
      {
        uint16_t nIdx = XY(nx, ny);

        if (bgLeds[nIdx] == targetColor)
        {
          bgLeds[nIdx] = fillColor;
          queue[tail++] = ((uint8_t)nx << 4) | ((uint8_t)ny & 0x0F);
        }
      }
    }
  }
}

void setup()
{
  pinMode(sw_pin, INPUT_PULLUP);

  FastLED.addLeds<CHIPSET, LED_PIN, COLOR_ORDER>(leds, NUM_LEDS).setCorrection(TypicalLEDStrip);
  FastLED.setBrightness(BRIGHTNESS);

  memset(bgLeds, 0, sizeof(bgLeds));
}

void loop()
{
  short valX = analogRead(pinX);
  short valY = analogRead(pinY);
  unsigned long cur_time = millis();
  bool buttonState = (digitalRead(sw_pin) == LOW);

  // -------------------------------------------------------------
  // 1. ОБРОБКА ЗАТИСНУТОЇ КНОПКИ (Вибір кольору, заливка, очищення)
  // -------------------------------------------------------------
  if (buttonState)
  {
    if (!buttonWasPressed)
    {
      buttonPressStartTime = cur_time;
      buttonWasPressed = true;
      colorChangedDuringPress = false;
    }

    if (cur_time - lastColorChangeTime >= colorChangeDelay)
    {
      // Зміна кольору (Вліво / Вправо)
      if (valX < 300)
      {
        colorIndex = (colorIndex == 0) ? PALETTE_SIZE - 1 : colorIndex - 1;
        lastColorChangeTime = cur_time;
        colorChangedDuringPress = true;
      }
      else if (valX > 700)
      {
        colorIndex = (colorIndex + 1) % PALETTE_SIZE;
        lastColorChangeTime = cur_time;
        colorChangedDuringPress = true;
      }
      // Заливка замкненої області (Вгору)
      else if (valY < 300)
      {
        floodFill(posX, posY, palette[colorIndex]);
        lastColorChangeTime = cur_time;
        colorChangedDuringPress = true;
      }
    }

    // Довге утримання (понад 2 сек) — Повне очищення
    if (!colorChangedDuringPress && (cur_time - buttonPressStartTime > 2000))
    {
      memset(bgLeds, 0, sizeof(bgLeds));
      buttonWasPressed = false;

      fill_solid(leds, NUM_LEDS, CRGB::White);
      FastLED.show();
      delay(150);
    }
  }
  else
  {
    // Якщо кнопку відпустили (короткий клік)
    if (buttonWasPressed)
    {
      if (!colorChangedDuringPress && (cur_time - buttonPressStartTime < 1000))
      {
        uint16_t index = XY(posX, posY);

        // Стирання при повторному натисканні тим самим кольором або зафарбовування
        if (bgLeds[index] == palette[colorIndex])
        {
          bgLeds[index] = CRGB::Black;
        }
        else
        {
          bgLeds[index] = palette[colorIndex];
        }
      }
      buttonWasPressed = false;
    }

    // -------------------------------------------------------------
    // 2. РУХ КУРСОРA (коли кнопка НЕ затиснута)
    // -------------------------------------------------------------
    if (cur_time - lastMoveTime > moveDelay)
    {
      if (valX < 300 && posX > 0)
      {
        posX--;
        lastMoveTime = cur_time;
      }
      else if (valX > 700 && posX < NUM_COLS - 1)
      {
        posX++;
        lastMoveTime = cur_time;
      }

      if (valY < 300 && posY < NUM_ROWS - 1)
      {
        posY++;
        lastMoveTime = cur_time;
      }
      else if (valY > 700 && posY > 0)
      {
        posY--;
        lastMoveTime = cur_time;
      }
    }
  }

  // -------------------------------------------------------------
  // 3. РЕНДЕРИНГ (Копіювання фону + відображення миготливого курсора)
  // -------------------------------------------------------------
  memcpy(leds, bgLeds, sizeof(leds));

  if ((cur_time / 250) % 2 == 0)
  {
    leds[XY(posX, posY)] = palette[colorIndex];
  }
  else
  {
    uint16_t idx = XY(posX, posY);
    if (bgLeds[idx] == CRGB(0, 0, 0))
    {
      leds[idx] = palette[colorIndex];
      leds[idx].nscale8(60); // Приглушений колір
    }
  }

  FastLED.show();
}