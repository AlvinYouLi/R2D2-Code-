#include <Servo.h>
#include <IRremote.h>

#define RECV_PIN 2

IRrecv irrecv(RECV_PIN);
decode_results results;

Servo left;
Servo right;

// Your defined Hex codes (use the Serial Monitor output if they need updating)
unsigned long IR_0    = 0xFF9867;
unsigned long IR_90   = 0xFFB04F;
unsigned long IR_180  = 0xFF30CF;
unsigned long IR_270  = 0xFF18E7;

unsigned long lastCode = 0;
int pos = 30;

void writeServos() {
    // 1. Constrain pos to safe limits (0 to 180 degrees)
    pos = constrain(pos, 0, 180);
    
    // 2. Control Servos
    // The 'left' servo moves directly with pos.
    left.write(pos);
    
    // REMEDY 1: The 'right' servo moves inversely (180 - pos) 
    // to synchronize movement when facing opposite directions.
    right.write(180 - pos);
    
    // 3. Serial Feedback
    Serial.print("Current Pos: ");
    Serial.println(pos);
}

void setup() {
    Serial.begin(38400);
    irrecv.enableIRIn();

    left.attach(9);
    right.attach(8);

    writeServos();
    Serial.println("IR ready...");
}

void loop() {
    if (irrecv.decode(&results)) {

        Serial.print("HEX: 0x");
        Serial.println(results.value, HEX);

        unsigned long code = results.value;

        if (code == 0xFFFFFFFF) {
            code = lastCode;
        } else {
            lastCode = code;
        }

        if (code == IR_0) {
            pos = 30;
            writeServos();
        }  
        else if (code == IR_90) {
            pos++;
            writeServos();
            // REMEDY 2: Delay added to stabilize increment speed 
            delay(50);
        }  
        else if (code == IR_180) {
            pos--;
            writeServos();
            // REMEDY 2: Delay added to stabilize decrement speed 
            delay(50);
        }

        irrecv.resume();
    }
}
