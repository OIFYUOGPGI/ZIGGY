
const int rightMotorPWM = 6; 
const int rightMotorDir = 7;
const int leftMotorDir  = 8;
const int leftMotorPWM  = 9; 

float currentSpeed = 0;
const int maxDriveSpeed = 170;   
const int maxTurnSpeed = 90;    
const float Kp = 0.15;          

unsigned long lastSignalTime = 0;
const int timeoutThreshold = 400; 

char targetCmd = 'S';

void setup() {
  Serial.begin(115200); 
  
  pinMode(rightMotorPWM, OUTPUT);
  pinMode(rightMotorDir, OUTPUT);
  pinMode(leftMotorDir, OUTPUT);
  pinMode(leftMotorPWM, OUTPUT);
  
  stopMotors();
}

void loop() {
  if (Serial.available() > 0) {
    while (Serial.available() > 1) { Serial.read(); } 
    targetCmd = Serial.read();
    lastSignalTime = millis();
  }

  if (millis() - lastSignalTime > timeoutThreshold) {
    targetCmd = 'S';
  }

  processMotion();
  delay(10); 

void processMotion() {
  int targetSpeed;
  if (targetCmd == 'S') {
    targetSpeed = 0;
  } else if (targetCmd == 'F' || targetCmd == 'B') {
    targetSpeed = maxTurnSpeed;  
  } else {
    targetSpeed = maxDriveSpeed; 
  }
  currentSpeed = currentSpeed + (Kp * (targetSpeed - currentSpeed));

  int finalSpeed = (int)currentSpeed;
  
  if (finalSpeed < 35 && targetCmd != 'S') finalSpeed = 0;

  switch (targetCmd) {
    case 'L': drive(finalSpeed, finalSpeed);   break; 
    case 'R': drive(-finalSpeed, -finalSpeed); break; 
    case 'B': drive(finalSpeed, -finalSpeed);  break; 
    case 'F': drive(-finalSpeed, finalSpeed);  break; 
    case 'S': slowStop();                      break; 
  }
}

void drive(int left, int right) {
  if (right >= 0) {
    analogWrite(rightMotorPWM, right);
    digitalWrite(rightMotorDir, LOW);
  } else {
    analogWrite(rightMotorPWM, 255 + right); 
    digitalWrite(rightMotorDir, HIGH);
  }

  if (left >= 0) {
    digitalWrite(leftMotorDir, LOW);
    analogWrite(leftMotorPWM, left);
  } else {
    digitalWrite(leftMotorDir, HIGH);
    analogWrite(leftMotorPWM, 255 + left);
  }
}

void slowStop() {
  if (currentSpeed > 5) {
    currentSpeed -= 2; 
    int s = (int)currentSpeed;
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
