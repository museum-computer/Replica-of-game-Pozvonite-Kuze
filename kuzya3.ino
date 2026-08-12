#include <Keyboard.h>
//ЭТА ВЕРСИЯ РАБОТАЕТ
//# (одиночное) → ENTER
//# # # (тройное) → ESC
//* → ENTER
//Цифры 0-9 → соответствующие цифры
//Через 120 секунд бездействия трубка вешается

// === ПИНЫ ПОДКЛЮЧЕНИЯ ===
// Модуль MT8870 (DTMF декодер)
const int PIN_DTMF_DV = 2;   // StD (Data Valid)
const int PIN_Q1 = 3;
const int PIN_Q2 = 4;
const int PIN_Q3 = 5;
const int PIN_Q4 = 6;

// Релейный модуль
const int PIN_RELAY = 7;      // HIGH → реле замкнуто (трубка снята)

// Аналоговый оптический датчик (фоторезистор, фотодиод, фототранзистор)
const int PIN_OPTICAL = A0;   // аналоговый вход

// === НАСТРОЙКИ ===
const unsigned long IDLE_TIMEOUT_MS = 120000;   // 120 секунд бездействия → положить трубку
const unsigned long TRIPLE_CLICK_MS = 500;      // максимальный интервал для тройного нажатия # (мс)

// НАСТРОЙКИ ОПТИЧЕСКОГО ДАТЧИКА
const int OPTICAL_THRESHOLD = 160;   // порог срабатывания (0-1023)

// Таблица DTMF (во FLASH)
const char dtmfChars[] PROGMEM = {
    '0','1','2','3','4','5','6','7',
    '8','9','0','*','#','B','C','D'
};

// Переменные для детекции нажатий #
struct HashDetector {
    unsigned long pressTime = 0;    // время первого нажатия
    int pressCount = 0;              // счётчик нажатий
    bool waiting = false;            // ожидание следующих нажатий
} hashDetector;

unsigned long lastDTMFTime = 0;
bool relayState = false;
bool idleMsgSent = false;
bool lastOpticalTrigger = false;

// Для периодического вывода статуса
unsigned long lastStatusPrint = 0;

void setup() {
    // Настройка пинов DTMF
    pinMode(PIN_DTMF_DV, INPUT);
    pinMode(PIN_Q1, INPUT);
    pinMode(PIN_Q2, INPUT);
    pinMode(PIN_Q3, INPUT);
    pinMode(PIN_Q4, INPUT);
    
    // Настройка реле
    pinMode(PIN_RELAY, OUTPUT);
    digitalWrite(PIN_RELAY, LOW);
 
   delay(5000); 
    // Инициализация
    Keyboard.begin();
//    Serial.begin(9600);
    delay(100);
    
    //Serial.println(F("========================================="));
    //Serial.println(F("   DTMF-клавиатура + оптический датчик"));
    //Serial.println(F("========================================="));
    //Serial.println(F("# - одиночное: ENTER"));
    //Serial.println(F("* - ENTER"));
    //Serial.println(F("# # # - тройное: ESC"));
    //Serial.print(F("Порог оптического датчика: "));
    //Serial.println(OPTICAL_THRESHOLD);
    //Serial.println(F("=========================================\n"));
}

void loop() {
    // ========== 1. ОБРАБОТКА DTMF ==========
    if (digitalRead(PIN_DTMF_DV) == HIGH) {
        delay(30); // антидребезг
        
        if (digitalRead(PIN_DTMF_DV) == LOW) {
            return;
        }
        
        //Serial.println(F("[DTMF] StD=HIGH, чтение кода..."));
        delay(50);
        
        uint8_t code = 0;
        code |= digitalRead(PIN_Q1);
        code |= digitalRead(PIN_Q2) << 1;
        code |= digitalRead(PIN_Q3) << 2;
        code |= digitalRead(PIN_Q4) << 3;
        
        //Serial.print(F("[DTMF] Код: "));
        //Serial.println(code);
        
        char key = pgm_read_byte(&dtmfChars[code]);
        
        // Преобразование символов
        if (key == '#') key = '*';
        else if (key == 'A') key = '#';
        
        //Serial.print(F("[DTMF] Символ: '"));
        //Serial.print(key);
        //Serial.println(F("'"));
        
        // Сброс таймера бездействия
        lastDTMFTime = millis();
        idleMsgSent = false;
        
        processDTMF(key);
    }
    
    // ========== 2. ТАЙМАУТ ОЖИДАНИЯ ДЛЯ # ==========
    // Если ожидаем следующие нажатия, но время вышло - отправляем ENTER
    if (hashDetector.waiting && (millis() - hashDetector.pressTime > TRIPLE_CLICK_MS)) {
        if (hashDetector.pressCount == 1) {
            // Было только одно нажатие - отправляем ENTER
            //Serial.println(F("[Keyboard] ENTER (одиночное #)"));
            Keyboard.write(KEY_RETURN);
        }
        // Сбрасываем детектор
        hashDetector.waiting = false;
        hashDetector.pressCount = 0;
        hashDetector.pressTime = 0;
    }
    
    // ========== 3. КОНТРОЛЬ ТАЙМАУТА БЕЗДЕЙСТВИЯ ==========
    if (relayState && !idleMsgSent && (millis() - lastDTMFTime > IDLE_TIMEOUT_MS)) {
        //Serial.println(F("[Таймаут] 120 секунд бездействия. Кладём трубку!"));
        digitalWrite(PIN_RELAY, LOW);
        relayState = false;
        idleMsgSent = true;
        //Serial.println(F("[Реле] РАЗОМКНУТО (трубка на рычаге)"));
    }
    
    // ========== 4. АНАЛОГОВЫЙ ОПТИЧЕСКИЙ ДАТЧИК ==========
    int opticalValue = analogRead(PIN_OPTICAL);
    
    static unsigned long lastOpticalPrint = 0;
    if (millis() - lastOpticalPrint > 1000) {
        //Serial.print(F("[Оптодатчик] A0 = "));
        //Serial.print(opticalValue);
        //Serial.print(F(" ("));
        //Serial.print((opticalValue * 5.0) / 1023.0, 2);
        //Serial.print(F(" В) - "));
        
        if (opticalValue > OPTICAL_THRESHOLD) {
          //  Serial.println(F("ОСВЕЩЁН"));
        } else {
           // Serial.println(F("ТЕМНО"));
        }
        lastOpticalPrint = millis();
    }
    
    bool currentlyTriggered = (opticalValue > OPTICAL_THRESHOLD);
    
    if (currentlyTriggered && !lastOpticalTrigger && !relayState) {
        //Serial.print(F("[Оптодатчик] СВЕТОВОЙ ИМПУЛЬС! Значение: "));
        //Serial.println(opticalValue);
        //Serial.println(F("[Оптодатчик] Снимаем трубку..."));
        delay(3000);//задержка 3 секунды перед снятием трубки
        digitalWrite(PIN_RELAY, HIGH);
        relayState = true;
        lastDTMFTime = millis();
        idleMsgSent = false;
        delay(50);
        //Serial.println(F("[Реле] ЗАМКНУТО (трубка снята)"));
    }
    else if (!currentlyTriggered && lastOpticalTrigger) {
        //Serial.println(F("[Оптодатчик] Свет пропал (жду следующего импульса)"));
    }
    
    lastOpticalTrigger = currentlyTriggered;
    
    // ========== 5. ПЕРИОДИЧЕСКИЙ СТАТУС ==========
    if (millis() - lastStatusPrint > 15000) {
        //Serial.print(F("[Статус] Реле: "));
        //Serial.print(relayState ? F("ЗАМКНУТО (трубка снята)") : F("РАЗОМКНУТО (трубка на рычаге)"));
        
        if (relayState) {
            unsigned long idleSec = (millis() - lastDTMFTime) / 1000;
          //  Serial.print(F(" | Бездействие: "));
          //  Serial.print(idleSec);
          //  Serial.print(F(" сек / "));
          //  Serial.print(IDLE_TIMEOUT_MS / 1000);
          //  Serial.print(F(" сек"));
        }
        //Serial.println();
        lastStatusPrint = millis();
    }
    
    delay(20);
}

// ========== ОБРАБОТКА DTMF ==========
void processDTMF(char key) {
    if (key >= '1' && key <= '9') {
        // Если ожидаем нажатия #, но пришла цифра - сбрасываем ожидание
        if (hashDetector.waiting) {
          //  Serial.println(F("[#] Ожидание прервано цифрой, сброс"));
            hashDetector.waiting = false;
            hashDetector.pressCount = 0;
        }
        
        //Serial.print(F("[Keyboard] Цифра: "));
        //Serial.println(key);
        Keyboard.print(key);
    }
    else if (key == '*') {
        // Если ожидаем нажатия #, но пришла * - сбрасываем ожидание
        if (hashDetector.waiting) {
          //  Serial.println(F("[#] Ожидание прервано *, сброс"));
            hashDetector.waiting = false;
            hashDetector.pressCount = 0;
        }
        
        // * отправляет ENTER
       // Serial.println(F("[Keyboard] ENTER (*)"));
        Keyboard.write(KEY_RETURN);
    }
    else if (key == '#') {
        unsigned long now = millis();
        
        if (!hashDetector.waiting) {
            // Первое нажатие - начинаем ожидание
            hashDetector.waiting = true;
            hashDetector.pressCount = 1;
            hashDetector.pressTime = now;
         //   Serial.println(F("[#] Первое нажатие #, ожидаем следующие..."));
        } 
        else {
            // Следующие нажатия в течение интервала
            if (now - hashDetector.pressTime <= TRIPLE_CLICK_MS) {
                hashDetector.pressCount++;
                hashDetector.pressTime = now;  // обновляем время для следующего ожидания
           //     Serial.print(F("[#] Нажатие # #"));
           //     Serial.print(hashDetector.pressCount);
           //     Serial.println(F(", ожидаем..."));
                
                // Если нажали 3 раза
                if (hashDetector.pressCount >= 3) {
             //       Serial.println(F("[Keyboard] ESC (тройное #)"));
                    Keyboard.write(KEY_ESC);
                    // Сбрасываем детектор
                    hashDetector.waiting = false;
                    hashDetector.pressCount = 0;
                    hashDetector.pressTime = 0;
                }
            }
            else {
                // Интервал превышен - сбрасываем и начинаем заново
               // Serial.println(F("[#] Интервал превышен, сброс"));
                hashDetector.waiting = true;
                hashDetector.pressCount = 1;
                hashDetector.pressTime = now;
            }
        }
    }
    else if (key == '0') {
        // Если ожидаем нажатия #, но пришёл 0 - сбрасываем ожидание
        if (hashDetector.waiting) {
            //Serial.println(F("[#] Ожидание прервано 0, сброс"));
            hashDetector.waiting = false;
            hashDetector.pressCount = 0;
        }
        
        //Serial.println(F("[Keyboard] 0"));
        Keyboard.print('0');
    }
    else if (key >= 'B' && key <= 'D') {
        //Serial.print(F("[DTMF] Спецсимвол: "));
        //Serial.println(key);
    }
}