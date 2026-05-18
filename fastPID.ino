/* 
 * SMART CART - ULTRA SMOOTH VERSION
 * Optimized for Raspberry Pi 5 Tracking
 */

// --- PIN CONFIGURATION ---
const int rightMotorPWM = 6; 
const int rightMotorDir = 7;
const int leftMotorDir  = 8;
const int leftMotorPWM  = 9; 

// --- SMOOTHING & PID PARAMETERS ---
float currentSpeed = 0;
const int maxDriveSpeed = 170;   // سرعة الحركة الطولية (تم تقليلها قليلاً للسلاسة)
const int maxTurnSpeed = 90;     // سرعة الدوران هادئة جداً لمنع فقدان الـ Tag
const float Kp = 0.15;           // قيمة منخفضة جداً تعني انتقال ناعم جداً كالحرير

unsigned long lastSignalTime = 0;
const int timeoutThreshold = 400; // توقف الأمان

char targetCmd = 'S';

void setup() {
  // الاتصال السريع مع Pi 5
  Serial.begin(115200); 
  
  pinMode(rightMotorPWM, OUTPUT);
  pinMode(rightMotorDir, OUTPUT);
  pinMode(leftMotorDir, OUTPUT);
  pinMode(leftMotorPWM, OUTPUT);
  
  stopMotors();
}

void loop() {
  // قراءة آخر أمر فقط وتنظيف الـ Buffer
  if (Serial.available() > 0) {
    while (Serial.available() > 1) { Serial.read(); } 
    targetCmd = Serial.read();
    lastSignalTime = millis();
  }

  // أمان: التوقف في حال فقدان الاتصال
  if (millis() - lastSignalTime > timeoutThreshold) {
    targetCmd = 'S';
  }

  processMotion();
  delay(10); // وقت معالجة ثابت لضمان استقرار الفلتر
}

void processMotion() {
  // 1. تحديد السرعة المستهدفة بناءً على نوع الحركة
  int targetSpeed;
  if (targetCmd == 'S') {
    targetSpeed = 0;
  } else if (targetCmd == 'F' || targetCmd == 'B') {
    targetSpeed = maxTurnSpeed;  // سرعة دوران منخفضة للثبات
  } else {
    targetSpeed = maxDriveSpeed; // سرعة حركة أمامية/خلفية
  }
  
  // 2. فلتر التنعيم (Exponential Smoothing)
  // هذا السطر هو سر النعومة، يمنع القفزات المفاجئة في السرعة
  currentSpeed = currentSpeed + (Kp * (targetSpeed - currentSpeed));

  int finalSpeed = (int)currentSpeed;
  
  // منع الطنين (Stall prevention)
  if (finalSpeed < 35 && targetCmd != 'S') finalSpeed = 0;

  // 3. تنفيذ الحركة (بناءً على الحروف التي تعمل في مشروعك)
  switch (targetCmd) {
    case 'L': drive(finalSpeed, finalSpeed);   break; // Forward
    case 'R': drive(-finalSpeed, -finalSpeed); break; // Backward
    case 'B': drive(finalSpeed, -finalSpeed);  break; // Turn Right
    case 'F': drive(-finalSpeed, finalSpeed);  break; // Turn Left
    case 'S': slowStop();                      break; // توقف ناعم
  }
}

void drive(int left, int right) {
  // موتور اليمين
  if (right >= 0) {
    analogWrite(rightMotorPWM, right);
    digitalWrite(rightMotorDir, LOW);
  } else {
    analogWrite(rightMotorPWM, 255 + right); 
    digitalWrite(rightMotorDir, HIGH);
  }

  // موتور اليسار
  if (left >= 0) {
    digitalWrite(leftMotorDir, LOW);
    analogWrite(leftMotorPWM, left);
  } else {
    digitalWrite(leftMotorDir, HIGH);
    analogWrite(leftMotorPWM, 255 + left);
  }
}

void slowStop() {
  // إذا كانت السرعة لا تزال عالية، خفضها تدريجياً
  if (currentSpeed > 5) {
    currentSpeed -= 2; // تباطؤ تدريجي حتى الصفر
    int s = (int)currentSpeed;
    // استمرار في آخر اتجاه لثوانٍ بسيطة أثناء التباطؤ لمنع الارتجاج
    // (اختياري: يمكنك فقط استدعاء stopMotors مباشرة)
  } else {
    currentSpeed = 0;
    stopMotors();
  }
}

void stopMotors() {
  analogWrite(rightMotorPWM, 0);
  digitalWrite(rightMotorDir, LOW);
  digitalWrite(leftMotorDir, LOW);
  analogWrite(leftMotorPWM, 0);
}
