#include <Arduino.h>
#include "audio.h"

#define TRIG_PIN 5
#define ECHO_PIN 18
#define DAC_PIN 25

// --- MODALITÀ DEBUG o NORMAL ---
//#define DEBUG_MODE
#define NORMAL_MODE

#define SOGLIA_MOVIMENTO_CM 20.0 
#define MAX_DISTANZA_VALIDA 400.0

// --- PARAMETRI GAUSSIANA PER LO SLEEP ---
#ifdef NORMAL_MODE
  #define MEDIA_SECONDI 224.0       // Il tempo medio di sleep (es. 2 minuti)
  #define DEVIAZIONE_STANDARD 77.0  // Quanto "larga" è la campana (il 68% dei valori cadrà tra 90 e 150 sec)
  #define MIN_SECONDI 5.0          // Limite di sicurezza minimo (taglia i valori estremi)
  #define MAX_SECONDI 300.0         // Limite di sicurezza massimo (taglia i valori estremi)
#endif

#ifdef DEBUG_MODE
  #define MEDIA_SECONDI 10.0        // Tempo medio di sleep ridotto per il debug
  #define DEVIAZIONE_STANDARD 10.0  // Deviazione standard più stretta per test più rapidi
  #define MIN_SECONDI 9.0           // Limite minimo rimane lo stesso
  #define MAX_SECONDI 11.0          // Limite massimo ridotto per test più rapidi 
#endif

#define MACELLO_RATE 20

const int sampleRate = 22050;
const int wavHeader = 44;

#define TEMPO_POLLING_US 300000ULL    
#define PAUSA_SUONO_US   100000000ULL // (Non usata per via del random, ma la lasciamo)

// --- VARIABILI IN MEMORIA RTC (Sopravvivono al Deep Sleep) ---
RTC_DATA_ATTR float distanzaPrecedente = 0.0;
RTC_DATA_ATTR bool primoAvvio = true; 
RTC_DATA_ATTR int contatoreSuoni = 0; // Contatore per sapere quante volte abbiamo suonato
RTC_DATA_ATTR int contatoreVariazioni = 0; // Due variazioni consecutive prima di suonare

void setup() {
  Serial.begin(115200);

  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);

  float distanzaAttuale = leggiDistanzaCm();
  Serial.print("Distanza: ");
  Serial.println(distanzaAttuale);

  bool movimentoRilevato = false;

  // Logica Movimento
  if (distanzaAttuale > 0) {    // solo se non è -1 insomma
    if (primoAvvio) {
      Serial.println("Primo avvio: calibrazione ambiente...");
      distanzaPrecedente = distanzaAttuale;
      primoAvvio = false;
    } else {
      float variazione = abs(distanzaAttuale - distanzaPrecedente);
      Serial.print("Variazione: ");
      Serial.println(variazione);

      if (variazione > SOGLIA_MOVIMENTO_CM) {
        contatoreVariazioni++;
        Serial.println("Prima variazione rilevata");
        
        //secondo controllino fast
        delay(40); //attesa di 40ms giusto nel fast
        distanzaAttuale = leggiDistanzaCm();
        variazione = abs(distanzaAttuale - distanzaPrecedente);
        if (variazione > SOGLIA_MOVIMENTO_CM) {
          contatoreVariazioni++;
          Serial.println("Seconda variazione confermata");
        } else {
          contatoreVariazioni = 0; // reset se non confermato
          Serial.println("Variazione non confermata dopo controllo fast, reset contatore.");
        }

        if (contatoreVariazioni >= 2) {
          movimentoRilevato = true;
          contatoreVariazioni = 0;
        }
      } else {
        contatoreVariazioni = 0;
      }

      distanzaPrecedente = distanzaAttuale;
    }
  } else {
    contatoreVariazioni = 0;
  }

  // Azione da eseguire se c'è movimento
  if (movimentoRilevato) {
    Serial.println("MOVIMENTO RILEVATO!");
    
    // Decide casualmente quale audio riprodurre con un dado a MACELLO_RATE facce
    int dado = (esp_random() % MACELLO_RATE) + 1; // 1..MACELLO_RATE
    Serial.print("Dado: ");
    Serial.println(dado);

    if (dado == 1) {
      Serial.println("Tutti dicono che dico le stesse cose, verissimo.......");
      riproduciSuono(audio2, audio2_len, audio2_vol);
    } else {
      Serial.println("Hee hee");
      riproduciSuono(audio, audio_len, audio_vol);
    }
    
    // Genera il tempo di pausa con distribuzione gaussiana
    float tempoGaussiano = generaGaussiana(MEDIA_SECONDI, DEVIAZIONE_STANDARD);

    // Clamping: assicuriamoci che il valore non esca dai limiti di sicurezza
    if (tempoGaussiano < MIN_SECONDI) tempoGaussiano = MIN_SECONDI;
    if (tempoGaussiano > MAX_SECONDI) tempoGaussiano = MAX_SECONDI;

    long secondiPausa = (long)tempoGaussiano;
    uint64_t pausaSuonoUs = (uint64_t)secondiPausa * 1000000ULL;

    Serial.print("Audio terminato. Dormo per ");
    Serial.print(secondiPausa);
    Serial.println(" secondi...");

    esp_sleep_enable_timer_wakeup(pausaSuonoUs);

    primoAvvio = true; // Forziamo una nuova calibrazione al risveglio
  } else {
    // Nessun movimento
    esp_sleep_enable_timer_wakeup(TEMPO_POLLING_US);
  }

  Serial.flush();
  esp_deep_sleep_start(); 
}

void loop() {
}



float generaGaussiana(float media, float devStd) {
  // Generiamo due valori uniformi tra 0.0 e 1.0 (escludendo lo zero per evitare log(0))
  float u1 = (esp_random() % 10000 + 1) / 10000.0; 
  float u2 = (esp_random() % 10000 + 1) / 10000.0;

  // Applichiamo la trasformata di Box-Muller
  float z0 = sqrt(-2.0 * log(u1)) * cos(2.0 * PI * u2);

  // Scaliamo in base a media e deviazione standard
  return media + (z0 * devStd);
}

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

// Funzione modificata: include Soft Start, Soft Stop e Spegnimento DAC
void riproduciSuono(const unsigned char* arrayAudio, unsigned int lunghezzaAudio, float volume) {
  
  // 1. SOFT START (adattato al volume)
  int puntoCentrale = 128;
  int targetStart = puntoCentrale + (128 * volume);
  for (int i = puntoCentrale; i <= targetStart; i++) {
    dacWrite(DAC_PIN, i);
    delayMicroseconds(50);
  }

  // 2. RIPRODUZIONE AUDIO
  const int delayCampione = 1000000 / sampleRate;
  for (unsigned int i = wavHeader; i < lunghezzaAudio; i++) {
    // Calcolo: trasliamo il campione in modo che 128 sia 0, 
    // applichiamo il volume e ritrasliamo a 128
    int campioneOriginale = arrayAudio[i];
    int valoreCorretto = puntoCentrale + ((campioneOriginale - puntoCentrale) * volume);
    
    dacWrite(DAC_PIN, valoreCorretto);
    delayMicroseconds(delayCampione);
  }

  // 3. SOFT STOP
  for (int i = targetStart; i >= 0; i--) { // Oppure verso 128 se preferisci
    dacWrite(DAC_PIN, i);
    delayMicroseconds(50);
  }

  dacDisable(DAC_PIN);
  pinMode(DAC_PIN, INPUT);
}


//prova un attimo per capire le branches 