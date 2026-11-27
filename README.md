# UN PEU

Clipper per macOS (AU / VST3 / Standalone), JUCE 8. Stile dei plugin SMOKER / USMMC, skin NERO (default), SENAPE, GRIGIO.

## Finestra principale
- **GAIN** (0..+24 dB) spinta nel clipper
- **DETAIL** quanto dettaglio salvi dal clipping (vedi sotto)
- **KNEE** 0 = muro, salendo la curva dell'algoritmo parte prima
- **OUT** (-24..+12 dB)
- Algoritmo in alto, 35 in 4 famiglie (menu a 3 colonne):
  - SMOOTH: HARD, CUBIC, QUINTIC, TANH, ATAN, ERF, SINE, ALGEBRAIC, SHARP, EXP, RATIONAL, GUDERMANN, CIRCLE, LOG
  - ANALOG: TUBE, TRIODE, PENTODE, DIODE, SILICON, GERMANIUM, LED, TRANSISTOR, OPAMP, TAPE, CONSOLE
  - DYNAMIC: ELASTIC (knee che segue la velocità del segnale), IRON (bassi morbidi, transienti duri), HYSTERESIS (l'attacco clippa dopo del rilascio)
  - CREATIVE: FOLD, TRIFOLD, BOUNCE, CHEBY, STEPS, RECTIFY, WRAP
  `UnPeuRender curves` disegna il catalogo di tutte le curve in `shots/algorithms.png`.
- Piede: oversampling 1x / 2x / 4x / 8x, DELTA (senti solo quello che il clipper toglie), CLIP in dB con spia
- Scope a destra: forma d'onda ferma (frame triggerato che si ridisegna sul posto, non scorre). Grigio = ingresso spinto,
  giallo = uscita, tinta gialla = la parte tagliata, tratteggio = ceiling, curva di trasferimento nell'angolo.

## Il motore DETAIL
Il clipping appiattisce i picchi e con loro i transienti e gli alti che ci viaggiano sopra. Tre modi:
- **SPLIT**: il segnale viene diviso (crossover complementare, ricostruzione perfetta) a FREQ. Il ceiling della parte bassa
  si abbassa in tempo reale di quanto serve agli alti (inviluppo con lookahead di 0.5 ms), quindi i bassi sbattono al muro e
  transienti/alti passano intatti sopra, restando sotto il ceiling. STEAL = quanto headroom possono rubare al massimo,
  SPEED = quanto in fretta lo restituiscono.
- **RESIDUE**: prende quello che il clipper ha tolto, tiene la parte sopra FREQ (il dettaglio) e lo rimette dentro lo spazio
  libero sotto il ceiling, con un limite morbido.
- **HYBRID**: SPLIT e poi RESIDUE su quello che manca ancora.

Test sul processor (12 dB di gain, TANH, 4x): correlazione degli alti sopra 4 kHz con l'originale da 0.76 (detail 0) a 0.91
(SPLIT 100), livello degli alti da -2.1 dB a circa 0 dB.

## Advanced (finestra floating)
CEILING, MIX (parallelo col segnale spinto), PUNCH (knee che si indurisce o ammorbidisce sui transienti), ASYM (armoniche pari),
EMPHASIS (shelf prima, inverso esatto dopo), LINK stereo; DETAIL MODE / FREQ / SPEED / STEAL; FILTER dell'oversampling
LINEAR o MINIMUM phase; SAFETY OFF / OS / TRUE (TRUE = mai sopra il ceiling, anche dopo il downsampling); DC BLOCK; MATCH
(OUT compensa GAIN); scope TIME, RANGE, HOLD, CURVE; skin.

## Build
Push su GitHub: la action `.github/workflows/build.yml` compila e carica `UNPEU-macOS.zip`.

In locale (Mac):

    cmake -B build -G Xcode -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"
    cmake --build build --config Release

Installazione: `UN PEU.component` in `~/Library/Audio/Plug-Ins/Components`, `UN PEU.vst3` in `~/Library/Audio/Plug-Ins/VST3`.

`-DUNPEU_BUILD_RENDER=ON` compila `UnPeuRender` (test DSP + screenshot dal vero processor ed editor).
