#include <Arduino.h>
#include "audio.h"

#define TRIG_PIN 5
#define ECHO_PIN 18
#define DAC_PIN 25

#define SOGLIA_MOVIMENTO_CM 20.0 
#define MAX_DISTANZA_VALIDA 400.0

const int sampleRate = 22050;
const int wavHeader = 44;

#define TEMPO_POLLING_US 500000ULL    
#define PAUSA_SUONO_US   100000000ULL 

// --- VARIABILI IN MEMORIA RTC (Sopravvivono al Deep Sleep) ---
RTC_DATA_ATTR float distanzaPrecedente = 0.0;
RTC_DATA_ATTR bool primoAvvio = true; 
RTC_DATA_ATTR int contatoreSuoni = 0; // Contatore per sapere quante volte abbiamo suonato

float leggiDistanzaCm() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);

  long durata = pulseIn(ECHO_PIN, HIGH, 30000);
  if (durata == 0) return -1;
  
  float dist = durata * 0.0343 / 2.0;
  if (dist > MAX_DISTANZA_VALIDA) return -1; 
  
  return dist;
}

// Funzione modificata: ora accetta l'array e la sua lunghezza come parametri
void riproduciSuono(const unsigned char* arrayAudio, unsigned int lunghezzaAudio) {
  const int delayCampione = 1000000 / sampleRate;

  for (unsigned int i = wavHeader; i < lunghezzaAudio; i++) {
    dacWrite(DAC_PIN, arrayAudio[i]);
    delayMicroseconds(delayCampione);
  }
  dacWrite(DAC_PIN, 128); // Riporta il DAC a zero (silenzio)
}

void setup() {
  Serial.begin(115200);

  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);

  float distanzaAttuale = leggiDistanzaCm();
  Serial.print("Distanza: ");
  Serial.println(distanzaAttuale);

  bool movimentoRilevato = false;

  // Logica Movimento
  if (distanzaAttuale > 0) { 
    if (primoAvvio) {
      Serial.println("Primo avvio: calibrazione ambiente...");
      distanzaPrecedente = distanzaAttuale;
      primoAvvio = false;
    } else {
      float variazione = abs(distanzaAttuale - distanzaPrecedente);
      
      if (variazione > SOGLIA_MOVIMENTO_CM) {
        movimentoRilevato = true;
      }
      distanzaPrecedente = distanzaAttuale;
    }
  }

  // Azione da eseguire se c'è movimento
  if (movimentoRilevato) {
    Serial.println("MOVIMENTO RILEVATO!");
    
    // Incrementiamo il contatore
    contatoreSuoni++;
    
    // Riattiviamo il DAC
    dacWrite(DAC_PIN, 128);
    
    // Controlliamo se è la 25esima volta
    if (contatoreSuoni >= 25) {
      Serial.println("Riproduco il SUONO SPECIALE (25esima volta)!");
      riproduciSuono(audio2, audio2_len); // Usa il secondo array
      
      contatoreSuoni = 0; // Resetta il contatore per ricominciare il ciclo
    } else {
      Serial.print("Riproduco il SUONO NORMALE. Esecuzione n. ");
      Serial.println(contatoreSuoni);
      riproduciSuono(audio, audio_len); // Usa il primo array
    }
    
    randomSeed(esp_random());
    long secondiPausa = random(50, 301);
    uint64_t pausaSuonoUs = (uint64_t)secondiPausa * 1000000ULL;

    Serial.print("Audio terminato. Dormo per ");
    Serial.print(secondiPausa);
    Serial.println(" secondi...");

    esp_sleep_enable_timer_wakeup(pausaSuonoUs);
    
  } else {
    // Nessun movimento
    esp_sleep_enable_timer_wakeup(TEMPO_POLLING_US);
  }

  Serial.flush();
  esp_deep_sleep_start(); 
}

void loop() {
}