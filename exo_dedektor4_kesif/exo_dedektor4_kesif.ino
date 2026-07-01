/* ============================================================================
   EXO-DEDEKTOR  —  Yasanabilirlik Indeksi (Yi)
   Takim G4L4KS1  ·  TEKNOFEST Insanlik Yararina Teknolojiler

   SERIAL GIRISI - iki yol:
   (A) 27 CISIMLIK SET : numara (1-27) veya ad gonderilir; Arduino kendi
       tablosundaki gozlem verisini kullanir.   ->  ANA HIKAYE
   (B) KESIF MODU      : arsivden gelen herhangi bir gezegen icin HAM veri
       gonderilir:  X;S;Tc;suKod;atmKod;R;rho;e;ad
       Ornek:  X;0.80;-12;2;2;1.10;5.2;0.05;Kepler-1649 c

   1. KATMAN (RENK)  : Yi = Bolge + Su + Atmosfer + Sicaklik   [0-10]
        Yesil >=7  |  Sari 4-6.9  |  Kirmizi <4   (3 AYRIK renk)
   2. KATMAN (YANIP SONME) : yalnizca YESIL adaylarda
        guven = kayalik(R<1.6) + yogun(rho>=3) + dairesel(e<0.2)   [0-3]
        3=sabit  2=yavas(500ms)  1=orta(250ms)  0=hizli(125ms)
        Sari/Kirmizi cisimler elenir -> sabit yanar.

   DONANIM: ORTAK ANOT RGB LED.
        kirmizi -> 11,  yesil -> 10,  mavi -> 9  (her biri 220 ohm)
        ortak (uzun) bacak -> 5V       (LED pin LOW olunca yanar)
   ============================================================================ */

const int kirmiziPin = 11;
const int yesilPin   = 10;
const int maviPin     = 9;
const int N = 27;

const char* AD[N] = {
  "Dunya","TRAPPIST-1e","TOI-700d","LHS1140b","Kepler-442b","TOI-715b","K2-18b",
  "Merkur","Titan","Mars","Europa","Gliese581g","Gliese581d","Gliese581c",
  "Jupiter","Saturn","Venus","Enceladus","Io","Gliese581b","HD69830b",
  "55Cancric","Neptun","Uranus","Ceres","Triton","Pluto"
};
const float S_[N] = {
  1.00,0.66,0.87,0.43,0.70,0.67,1.00,6.67,0.011,0.43,0.037,0.86,0.30,2.60,
  0.037,0.011,1.91,0.011,0.037,7.70,97.0,10.4,0.0011,0.0027,0.13,0.0011,0.00064
};
const int Tc[N] = {
  -18,-23,-4,-38,-40,7,-18,167,-179,-63,-171,-45,-77,22,
  -163,-192,-43,-198,-163,137,327,180,-226,-215,-105,-235,-229
};
const int suK[N]  = {4,3,2,3,2,2,2,0,2,2,3,2,2,1,1,1,0,3,0,0,0,0,1,1,2,2,2};
const int atmK[N] = {4,2,2,3,2,2,1,0,3,1,0,2,2,1,1,1,1,0,1,1,1,1,1,1,0,1,1};
const float Rr[N] = {
  1.00,0.92,1.17,1.73,1.34,1.55,2.61,0.38,0.404,0.53,0.245,1.40,1.60,1.50,
  11.2,9.45,0.95,0.040,0.286,3.50,2.50,2.50,3.88,4.00,0.074,0.212,0.186
};
const float rho[N] = {
  5.51,5.65,0,5.90,0,0,2.67,5.43,1.88,3.93,3.01,0,0,0,
  1.33,0.69,5.24,1.61,3.53,0,0,0,1.64,1.27,2.16,2.06,1.85
};
const float ecc[N] = {
  0.017,0.005,0.00,0.04,0.04,0.00,0.09,0.206,0.03,0.093,0.01,0.00,0.25,0.07,
  0.05,0.06,0.007,0.00,0.00,0.03,0.10,0.05,0.01,0.05,0.08,0.00,0.25
};

const float SU[5]  = {0.0, 0.75, 1.5, 2.5, 3.0};
const float ATM[5] = {0.0, 0.5,  1.0, 1.5, 2.0};

// --- Anlik LED durumu ---
int curR = 0, curG = 0, curB = 0;
int curPeriod = 0;
bool ledOn = true;
unsigned long lastToggle = 0;

// --- ORTAK ANOT LED kontrolu ---
void ledYak(int r, int g, int b) {
  analogWrite(kirmiziPin, 255 - r);
  analogWrite(yesilPin,   255 - g);
  analogWrite(maviPin,    255 - b);
}
void ledSondur() {
  analogWrite(kirmiziPin, 255);
  analogWrite(yesilPin,   255);
  analogWrite(maviPin,    255);
}

// --- Formul parcalari ---
float bolge(float s) {
  if (s >= 0.35 && s <= 1.10) return 2.0;
  if ((s >= 0.25 && s < 0.35) || (s > 1.10 && s <= 1.50)) return 1.0;
  return 0.0;
}
float sicaklik(int t) {
  if (t >= -45 && t <= 10) return 3.0;
  if ((t >= -65 && t < -45) || (t > 10 && t <= 35)) return 2.0;
  if ((t >= -90 && t < -65) || (t > 35 && t <= 70)) return 1.0;
  if ((t >= -120 && t < -90) || (t > 70 && t <= 130)) return 0.5;
  return 0.0;
}

// --- ORTAK CEKIRDEK: ham parametrelerden Yi + iki katman + LED + rapor ---
void uygula(float S, int Tc_, int su, int atm, float R, float yog, float e, String nm) {
  if (su < 0) su = 0; if (su > 4) su = 4;
  if (atm < 0) atm = 0; if (atm > 4) atm = 4;

  float yi = bolge(S) + SU[su] + ATM[atm] + sicaklik(Tc_);

  // 1. KATMAN: 3 AYRIK renk
  if (yi >= 7)      { curR = 0;   curG = 255; curB = 0; }
  else if (yi >= 4) { curR = 255; curG = 255; curB = 0; }
  else              { curR = 255; curG = 0;   curB = 0; }
  const char* renkAd = (yi >= 7) ? "YESIL" : ((yi >= 4) ? "SARI" : "KIRMIZI");

  // 2. KATMAN: yalnizca yesil adaylarda
  int guven = -1;
  if (yi >= 7.0) {
    guven = (R < 1.6 ? 1 : 0) + (yog >= 3.0 ? 1 : 0) + (e < 0.2 ? 1 : 0);
    int ms[4] = {125, 250, 500, 0};
    curPeriod = ms[guven];
  } else {
    curPeriod = 0;
  }
  ledOn = true; lastToggle = millis();

  Serial.println();
  Serial.print(F(">> ")); Serial.print(nm);
  Serial.print(F("  |  Yi=")); Serial.print(yi, 1);
  Serial.print(F("  |  Renk=")); Serial.print(renkAd);
  if (yi >= 7.0) {
    Serial.print(F("  |  ADAY  |  guven=")); Serial.print(guven); Serial.print(F("/3  |  blink="));
    if (curPeriod == 0) Serial.println(F("SABIT"));
    else { Serial.print(curPeriod); Serial.println(F("ms")); }
  } else {
    Serial.println(F("  |  ELENDI (sabit)"));
  }
}

// (A) 27 cisimlik setten secim
void hesapla(int i) {
  uygula(S_[i], Tc[i], suK[i], atmK[i], Rr[i], rho[i], ecc[i], String(AD[i]));
}

// (B) Kesif modu: "X;S;Tc;su;atm;R;rho;e;ad"
void kesifKomutu(String s) {
  s = s.substring(2);            // "X;" kismini at
  float v[7]; String nm = "?";
  int start = 0;
  for (int f = 0; f < 8; f++) {
    int sep = s.indexOf(';', start);
    String part = (sep == -1) ? s.substring(start) : s.substring(start, sep);
    part.trim();
    if (f < 7) v[f] = part.toFloat();
    else       nm = part;
    if (sep == -1) break;
    start = sep + 1;
  }
  // v: S, Tc, su, atm, R, rho, e
  uygula(v[0], (int)v[1], (int)v[2], (int)v[3], v[4], v[5], v[6], nm);
}

void isleGiris(String g) {
  g.trim();
  if (g.length() == 0) return;

  if (g.startsWith("X;") || g.startsWith("x;")) { kesifKomutu(g); return; }   // KESIF MODU

  bool sayi = true;
  for (unsigned int k = 0; k < g.length(); k++) {
    if (!isDigit(g[k])) { sayi = false; break; }
  }
  int idx = -1;
  if (sayi) {
    int no = g.toInt();
    if (no >= 1 && no <= N) idx = no - 1;
  } else {
    for (int i = 0; i < N; i++) if (g.equalsIgnoreCase(AD[i])) { idx = i; break; }
  }
  if (idx >= 0) hesapla(idx);
  else { Serial.print(F("Bulunamadi: ")); Serial.println(g); }
}

void menuYaz() {
  Serial.println(F("=========================================="));
  Serial.println(F(" EXO-DEDEKTOR  -  Gezegen Secimi"));
  Serial.println(F(" (A) Numara (1-27) veya ad gonderin"));
  Serial.println(F(" (B) Kesif: X;S;Tc;su;atm;R;rho;e;ad"));
  Serial.println(F("------------------------------------------"));
  for (int i = 0; i < N; i++) {
    Serial.print(i + 1); Serial.print(F("=")); Serial.print(AD[i]);
    if (i % 3 == 2) Serial.println(); else Serial.print(F("   "));
  }
  Serial.println(); Serial.println(F("=========================================="));
}

void setup() {
  pinMode(kirmiziPin, OUTPUT); pinMode(yesilPin, OUTPUT); pinMode(maviPin, OUTPUT);
  ledSondur();
  Serial.begin(9600);
  menuYaz();
}

void loop() {
  if (Serial.available()) {
    String g = Serial.readStringUntil('\n');
    isleGiris(g);
  }
  if (curPeriod == 0) {
    ledYak(curR, curG, curB);
  } else {
    if (millis() - lastToggle >= (unsigned long)curPeriod) { ledOn = !ledOn; lastToggle = millis(); }
    if (ledOn) ledYak(curR, curG, curB);
    else       ledSondur();
  }
}
