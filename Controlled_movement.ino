#include <Wire.h>
#include <hd44780.h>
#include <hd44780ioClass/hd44780_I2Cexp.h>
#include <PS2X_lib.h>

#define PS2_DAT        A0
#define PS2_CMD        A1
#define PS2_SEL        A2
#define PS2_CLK        A3

#define pressures      false
#define rumble         false

#define PIN_E1         10   
#define PIN_M1         12   
#define PIN_E2         11   
#define PIN_M2         13   

const int MAX_PWM   = 255;
const int MIN_PWM   = 75;
const int DEADZONE  = 22;

int baseSpeed       = 190; 
int turnDiff        = 90;  

PS2X ps2x;
int ps2Error = -1;
hd44780_I2Cexp lcd;

String lastLcdLine = "";

void showStatus(const String &dirText, int spdValue) {
  String line = dirText + " | S:" + String(spdValue);
  
  while (line.length() < 16) line += " ";
  line = line.substring(0, 16);

  if (line != lastLcdLine) {
    lastLcdLine = line;
    lcd.setCursor(0, 1);
    lcd.print(line);
  }
}

void applyDrive(int m1Dir, int pwm1, int m2Dir, int pwm2) {
  pwm1 = constrain(pwm1, 0, MAX_PWM);
  pwm2 = constrain(pwm2, 0, MAX_PWM);

  digitalWrite(PIN_M1, m1Dir);
  digitalWrite(PIN_M2, m2Dir);
  analogWrite(PIN_E1, pwm1);
  analogWrite(PIN_E2, pwm2);
}

void stopMove() {
  analogWrite(PIN_E1, 0);
  analogWrite(PIN_E2, 0);
  showStatus("Dung", 0);
}

void setup() {
  pinMode(PIN_E1, OUTPUT);
  pinMode(PIN_M1, OUTPUT);
  pinMode(PIN_E2, OUTPUT);
  pinMode(PIN_M2, OUTPUT);

  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("PS2 Robot Ready ");
  showStatus("Dung", 0);

  ps2Error = ps2x.config_gamepad(PS2_CLK, PS2_CMD, PS2_SEL, PS2_DAT, pressures, rumble);
  if (ps2Error != 0) {
    lcd.setCursor(0, 0);
    lcd.print("PS2 Loi ket noi ");
  }
}

void loop() {
  if (ps2Error != 0) {
    static unsigned long lastRetry = 0;
    if (millis() - lastRetry > 2000) {
      lastRetry = millis();
      ps2Error = ps2x.config_gamepad(PS2_CLK, PS2_CMD, PS2_SEL, PS2_DAT, pressures, rumble);
      if (ps2Error == 0) {
        lcd.setCursor(0, 0);
        lcd.print("PS2 Robot Ready ");
      }
    }
    return;
  }

  ps2x.read_gamepad(false, 0);

  
  if (ps2x.ButtonPressed(PSB_CIRCLE)) {
    baseSpeed = min(255, baseSpeed + 20);
  }
  if (ps2x.ButtonPressed(PSB_SQUARE)) {
    baseSpeed = max(80, baseSpeed - 20);
  }

  
  int ly = ps2x.Analog(PSS_LY);
  int rx = ps2x.Analog(PSS_RX);

  
  int rawBackForward = 128 - ly; 
  int rawTurn        = rx - 128; 

  bool analogActive = (abs(rawBackForward) > DEADZONE) || (abs(rawTurn) > DEADZONE);

  if (analogActive) {
    int bfMag = 0;
    if (abs(rawBackForward) > DEADZONE) {
      bfMag = map(abs(rawBackForward), DEADZONE, 128, MIN_PWM, MAX_PWM);
      if (rawBackForward < 0) bfMag = -bfMag; 
    }

    int turnMag = 0;
    if (abs(rawTurn) > DEADZONE) {
      turnMag = map(abs(rawTurn), DEADZONE, 127, MIN_PWM, MAX_PWM);
      if (rawTurn < 0) turnMag = -turnMag; 
    }

    int m1Dir, m2Dir, pwm1, pwm2;
    String label = "Dung";
    int showSpd = max(abs(bfMag), abs(turnMag));

    if (abs(bfMag) == 0 && abs(turnMag) > 0) {
      if (turnMag < 0) {
        m1Dir = HIGH; m2Dir = HIGH; pwm1 = abs(turnMag); pwm2 = abs(turnMag);
        label = "Trai";
      } else {
        m1Dir = LOW;  m2Dir = LOW;  pwm1 = abs(turnMag); pwm2 = abs(turnMag);
        label = "Phai";
      }
    } else if (bfMag < 0) {
      
      m1Dir = HIGH; m2Dir = LOW;
      pwm1 = abs(bfMag);
      pwm2 = abs(bfMag);
      if (turnMag < 0) {
        pwm1 = max(0, pwm1 - abs(turnMag) / 2);
        label = "Tien+Trai";
      } else if (turnMag > 0) {
        pwm2 = max(0, pwm2 - abs(turnMag) / 2);
        label = "Tien+Phai";
      } else {
        label = "Tien";
      }
    } else {
      
      m1Dir = LOW; m2Dir = HIGH;
      pwm1 = abs(bfMag);
      pwm2 = abs(bfMag);
      if (turnMag < 0) {
        pwm1 = max(0, pwm1 - abs(turnMag) / 2);
        label = "Lui+Trai";
      } else if (turnMag > 0) {
        pwm2 = max(0, pwm2 - abs(turnMag) / 2);
        label = "Lui+Phai";
      } else {
        label = "Lui";
      }
    }

    applyDrive(m1Dir, pwm1, m2Dir, pwm2);
    showStatus(label, showSpd);
    return;
  }

  
  bool up    = ps2x.Button(PSB_PAD_UP);
  bool down  = ps2x.Button(PSB_PAD_DOWN);
  bool left  = ps2x.Button(PSB_PAD_LEFT);
  bool right = ps2x.Button(PSB_PAD_RIGHT);

  if (up && !down) {
    int pwm1 = baseSpeed;
    int pwm2 = baseSpeed;
    String label = "Lui";
    if (left && !right) {
      pwm1 = max(0, baseSpeed - turnDiff);
      label = "Lui+Trai";
    } else if (right && !left) {
      pwm2 = max(0, baseSpeed - turnDiff);
      label = "Lui+Phai";
    }
    applyDrive(LOW, pwm1, HIGH, pwm2);
    showStatus(label, baseSpeed);
  } else if (down && !up) {
    int pwm1 = baseSpeed;
    int pwm2 = baseSpeed;
    String label = "Tien";
    if (left && !right) {
      pwm1 = max(0, baseSpeed - turnDiff);
      label = "Tien+Trai";
    } else if (right && !left) {
      pwm2 = max(0, baseSpeed - turnDiff);
      label = "Tien+Phai";
    }
    applyDrive(HIGH, pwm1, LOW, pwm2);
    showStatus(label, baseSpeed);
  } else if (left && !right) {
    applyDrive(HIGH, baseSpeed, HIGH, baseSpeed);
    showStatus("Trai", baseSpeed);
  } else if (right && !left) {
    applyDrive(LOW, baseSpeed, LOW, baseSpeed);
    showStatus("Phai", baseSpeed);
  } else {
    stopMove();
  }
}
