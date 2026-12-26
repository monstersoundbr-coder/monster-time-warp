// =============================================================================
//  MONSTER TIME WARP - motor de audio (Monster Sound BR)
//  C++ puro, sem JUCE: mudanca de velocidade, loops, scratch, gate, filtros,
//  delay, reverb e riser. Parado, o som passa sem nenhuma alteracao.
// =============================================================================
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace mtw
{
constexpr float PI = 3.14159265358979f;
inline float clampf (float x, float a, float b) { return x < a ? a : (x > b ? b : x); }
inline float smooth01 (float x) { x = clampf (x, 0, 1); return x * x * (3 - 2 * x); }

enum Mode { BpmDown, BpmUp, TapeStop, Stutter, Reverse, Gate, Filtro, Espaco, Scratch, Riser, NumModes };

// duracoes do knob TEMPO, em batidas
constexpr int numTempos = 10;
constexpr float tempoBeats[numTempos] = { 1, 2, 4, 8, 12, 16, 24, 32, 48, 64 };

// ---------- presets: 10 tipos x 10 variacoes x 10 sabores = 1000 ----------
struct Variant
{
    const char* name;
    float target, curve, fx, riser;   // posicao inicial dos knobs
    int tempo;                        // indice em tempoBeats
    int sub;                          // comportamento especifico do tipo
    float loop;                       // tamanho do loop / trecho, em batidas
    bool keepPitch;                   // muda a velocidade sem mudar o tom
};

struct Flavour
{
    const char* name;
    float drive, crush, flanger, phone, gate, delay, verb, hp, width, noise, siren, tail;
};

inline const Variant& variant (int preset)
{
    static const Variant v[NumModes][10] = {
    { // BPM DOWN  sub: 0 reto, 1 fita ondulando, 2 em degraus, 3 cai e volta
      {"Lua Caindo",.50f,.55f,.45f,.15f,3,0,0,false},{"Freio Lento",.35f,.20f,.40f,.10f,5,0,0,false},{"Lama Roxa",.70f,.50f,.60f,.05f,3,1,0,false},{"Gravidade",.80f,.85f,.45f,.20f,3,0,0,false},{"Sono Profundo",.60f,.40f,.55f,.00f,5,1,0,true},
      {"Queda Livre",.90f,.70f,.40f,.25f,2,0,0,false},{"Pântano",.55f,.30f,.70f,.05f,3,2,0,false},{"Motor Morrendo",.85f,.60f,.50f,.10f,3,2,0,false},{"Meia Velocidade",.50f,.10f,.35f,.10f,2,0,0,true},{"Buraco Negro",.95f,.90f,.80f,.35f,5,1,0,false} },
    { // BPM UP
      {"Foguete",.65f,.60f,.40f,.40f,3,0,4,false},{"Coração Acelerado",.45f,.40f,.35f,.25f,3,0,1,true},{"Pé na Tábua",.80f,.75f,.45f,.45f,3,0,2,false},{"Turbina",.90f,.50f,.50f,.60f,3,1,1,false},{"Cometa",.70f,.90f,.60f,.50f,5,0,4,false},
      {"Full On Rush",.60f,.55f,.40f,.35f,5,0,4,true},{"Pânico",1.0f,.65f,.55f,.55f,2,1,1,false},{"Decolagem",.55f,.85f,.45f,.60f,5,0,2,true},{"Hipervelocidade",1.0f,.45f,.50f,.40f,3,2,.5f,false},{"Dobro do Tempo",.67f,.10f,.30f,.20f,2,0,4,true} },
    { // TAPE STOP sub: 0 limpo, 1 ondulado, 2 falhando, 3 para e religa
      {"Mão no Disco",1,.30f,.20f,0,0,0,0,false},{"Fita Mastigada",1,.50f,.50f,0,2,2,0,false},{"Queda de Luz",1,.70f,.30f,0,1,0,0,false},{"Freio Seco",1,.10f,.10f,0,0,0,0,false},{"Toca Fitas",1,.50f,.40f,0,2,1,0,false},
      {"Apagão",1,.90f,.60f,0,1,0,0,false},{"Motor Off",1,.40f,.35f,0,3,1,0,false},{"Parada Suja",1,.60f,.70f,0,1,2,0,false},{"Último Suspiro",1,.80f,.60f,.10f,3,1,0,false},{"Para e Volta",1,.40f,.30f,0,2,3,0,false} },
    { // STUTTER sub = desenho das repeticoes
      {"Metralha",.30f,.50f,.35f,.30f,2,5,.25f,false},{"Gagueira",.10f,.40f,.30f,.10f,1,1,1,false},{"Roll Psy",.35f,.55f,.40f,.40f,3,0,4,false},{"Escadinha",.20f,.45f,.35f,.30f,3,1,1,false},{"Triplet Monster",.25f,.50f,.40f,.25f,3,2,1,false},
      {"Picotado",.05f,.30f,.30f,.05f,2,3,.5f,false},{"Chuva de Kick",.15f,.50f,.30f,.35f,3,4,1,false},{"Rolo 32",.40f,.60f,.45f,.45f,2,5,.125f,false},{"Serra",.90f,.65f,.50f,.40f,3,0,2,false},{"Dente de Monstro",.70f,.70f,.60f,.50f,3,6,1,false} },
    { // REVERSE loop 0 = continuo
      {"Volta no Tempo",.50f,.50f,.35f,.10f,2,0,0,false},{"Sugada",.75f,.80f,.50f,.30f,1,0,0,false},{"Espelho",.50f,.30f,.25f,.00f,2,0,2,false},{"Rebobina",1.0f,.60f,.40f,.15f,1,1,0,false},{"Maré",.50f,.40f,.70f,.05f,3,0,4,false},
      {"Portal",.65f,.70f,.65f,.40f,3,1,1,false},{"Inverso Sujo",.50f,.40f,.75f,.10f,2,0,.5f,false},{"Aspirador",.90f,.90f,.55f,.45f,2,0,0,false},{"Déjà Vu",.50f,.20f,.40f,.00f,3,0,1,false},{"Fantasma",.35f,.40f,.85f,.05f,3,1,2,false} },
    { // GATE sub = desenho ritmico
      {"Trance Gate",.95f,.40f,.35f,.15f,3,0,0,false},{"Pisca",1,.20f,.25f,.05f,2,1,0,false},{"Morse",1,.30f,.30f,.05f,3,2,0,false},{"Portão Psy",.95f,.45f,.40f,.25f,3,3,0,false},{"Helicóptero",.90f,.60f,.35f,.30f,3,4,0,false},
      {"Strobo",1,.70f,.45f,.35f,2,5,0,false},{"Corta Corta",1,.25f,.30f,.10f,2,6,0,false},{"Pulso",.80f,.35f,.40f,.10f,3,7,0,false},{"Semicolcheia",1,.40f,.30f,.15f,3,8,0,false},{"Ziguezague",.95f,.50f,.45f,.20f,3,9,0,false} },
    { // FILTRO sub: 0 HP, 1 LP, 2 BP, 3 acido, 4 formante, 5 HP ressonante, 6 LP pulsando
      {"Subaquático",.80f,.45f,.35f,.00f,3,1,0,false},{"Rádio Velho",.60f,.30f,.62f,.05f,3,2,0,false},{"High Pass Drop",.75f,.55f,.40f,.35f,3,0,0,false},{"Ácido",.80f,.50f,.45f,.15f,3,3,0,false},{"Telefone",.90f,.20f,.65f,.05f,2,2,0,false},
      {"Varredura",.90f,.50f,.50f,.40f,5,5,0,false},{"Formante",.70f,.40f,.40f,.10f,3,4,0,false},{"Ressonância",.65f,.60f,.45f,.25f,3,5,0,false},{"Porão",.95f,.50f,.30f,.00f,3,1,0,false},{"Ar Rarefeito",1.0f,.70f,.55f,.50f,5,6,0,false} },
    { // ESPACO sub: 0 reverb, 1 delay, 2 os dois, 3 congela
      {"Catedral",.75f,.50f,.70f,.05f,3,0,0,false},{"Eco Dub",.70f,.45f,.70f,.05f,3,1,.75f,false},{"Caverna",.85f,.55f,.75f,.10f,3,2,.5f,false},{"Órbita",.65f,.40f,.60f,.15f,5,1,.375f,false},{"Nebulosa",.80f,.60f,.80f,.20f,5,2,1,false},
      {"Eco Infinito",.90f,.50f,.80f,.10f,3,3,.5f,false},{"Congelado",1.0f,.30f,.70f,.05f,2,3,.125f,false},{"Templo",.60f,.35f,.65f,.00f,3,0,0,false},{"Abismo",.95f,.75f,.85f,.25f,5,2,1.5f,false},{"Aurora",.70f,.50f,.75f,.35f,5,0,0,false} },
    { // SCRATCH sub = movimento da mao
      {"DJ Bêbado",.70f,.40f,.35f,.05f,2,3,1,false},{"Baby Scratch",.50f,.20f,.20f,.00f,1,0,.5f,false},{"Vai e Volta",.60f,.40f,.30f,.05f,2,0,1,false},{"Transformer",.60f,.40f,.30f,.05f,2,2,.5f,false},{"Chirp",.55f,.50f,.30f,.05f,2,1,.5f,false},
      {"Mão Nervosa",.90f,.70f,.40f,.20f,2,0,.25f,false},{"Arranhão",.80f,.50f,.60f,.10f,1,4,.5f,false},{"Disco Torto",.35f,.30f,.35f,.00f,3,3,2,false},{"Puxada",.75f,.60f,.45f,.15f,1,4,1,false},{"Garra",1.0f,.60f,.55f,.25f,2,2,.25f,false} },
    { // RISER sub: 0 vento, 1 sirene, 2 ruido, 3 laser, 4 tudo
      {"Vento Solar",.50f,.55f,.30f,.60f,5,0,0,false},{"Sirene",.70f,.50f,.30f,.55f,3,1,0,false},{"Ruído Branco",.60f,.50f,.25f,.65f,3,2,0,false},{"Laser Up",.90f,.60f,.35f,.55f,3,3,0,false},{"Tensão Máxima",.90f,.75f,.55f,.75f,5,4,0,false},
      {"Tempestade",.60f,.65f,.65f,.70f,5,0,0,false},{"Alarme",.55f,.30f,.35f,.50f,3,1,0,false},{"Sobe Tudo",1.0f,.60f,.50f,.65f,5,4,0,false},{"Enxame",.75f,.55f,.50f,.55f,3,3,0,false},{"Erupção",.85f,.90f,.60f,.80f,3,4,0,false} } };
    preset = std::clamp (preset, 0, 999);
    return v[preset / 100][preset / 10 % 10];
}

inline const Flavour& flavour (int preset)
{   //               drive crush flang phone gate delay verb  hp   width noise siren tail(s)
    static const Flavour f[10] = {
        {"Limpo",     0,   0,    0,    0,    0,   0,    .10f,.10f,0,   0,    0,   .10f},
        {"Dub",       .10f,0,    0,    0,    0,   .85f, .15f,.25f,.2f, 0,    0,   .45f},
        {"Catedral",  0,   0,    0,    0,    0,   .10f, .90f,.35f,.4f, 0,    0,   .50f},
        {"Sujo",      .90f,.10f, 0,    0,    0,   0,    .10f,.05f,0,   .05f, 0,   .10f},
        {"Lo-Fi",     .30f,.90f, 0,    .15f, 0,   0,    .10f,.05f,0,   0,    0,   .10f},
        {"Jato",      .10f,0,    .95f, 0,    0,   .15f, .20f,.15f,.5f, .15f, 0,   .20f},
        {"Rádio",     .45f,.15f, 0,    1.0f, 0,   .10f, .10f,0,   0,   0,    0,   .12f},
        {"Strobo",    .10f,0,    0,    0,    .95f,.25f, .20f,.20f,.3f, 0,    0,   .20f},
        {"Tensão",    .10f,0,    .15f, 0,    0,   .25f, .35f,.90f,.4f, .45f, .35f,.20f},
        {"Monstro",   .70f,.25f, .50f, 0,    .35f,.40f, .45f,.45f,.6f, .25f, .20f,.30f} };
    return f[std::clamp (preset, 0, 999) % 10];
}

// ---------- blocos de audio ----------
struct Svf   // filtro de estado variavel (TPT)
{
    float a = 0, b = 0, g = .1f, k = 1, d = 1;
    void set (float hz, float res, float sr) { g = std::tan (PI * clampf (hz, 12, sr * .46f) / sr); k = 2 - 1.94f * clampf (res, 0, 1); d = 1 / (1 + g * (g + k)); }
    void run (float x, float& lp, float& bp, float& hp) { hp = (x - (g + k) * a - b) * d; float v1 = g * hp; bp = v1 + a; a = bp + v1; float v2 = g * bp; lp = v2 + b; b = lp + v2; }
    void reset() { a = b = 0; }
};

struct Reverb   // FDN de 8 linhas
{
    std::vector<float> buf[8]; int pos[8] {}; float lp[8] {};
    void prepare (double sr) { static const float ms[8] = { 31.7f, 37.9f, 43.3f, 50.9f, 57.1f, 66.3f, 73.7f, 83.9f }; for (int i = 0; i < 8; ++i) { buf[i].assign ((size_t) (ms[i] * .001 * sr) + 1, 0.f); pos[i] = 0; lp[i] = 0; } }
    void clear() { for (int i = 0; i < 8; ++i) { std::fill (buf[i].begin(), buf[i].end(), 0.f); lp[i] = 0; } }
    void run (float l, float r, float fb, float damp, float& ol, float& or_)
    {
        float o[8], s = 0;
        for (int i = 0; i < 8; ++i) { o[i] = buf[i][(size_t) pos[i]]; lp[i] += damp * (o[i] - lp[i]); o[i] = lp[i]; s += o[i]; }
        s *= .25f;
        for (int i = 0; i < 8; ++i) { buf[i][(size_t) pos[i]] = ((i & 1) ? r : l) * .5f + (o[i] - s) * fb; if (++pos[i] >= (int) buf[i].size()) pos[i] = 0; }
        ol = (o[0] - o[2] + o[4] - o[6]) * .6f; or_ = (o[1] - o[3] + o[5] - o[7]) * .6f;
    }
};

struct Knobs { int preset = 0, tempo = 3; float target = .5f, curve = .5f, fx = .4f, riser = .2f, mix = 1; bool warp = false, autoDrop = false; };
struct Host { double bpm = 145, ppq = 0; bool playing = false; };

class Engine
{
public:
    std::atomic<float> uiRate { 1 }, uiProg { 0 }; std::atomic<bool> uiActive { false }; std::atomic<int> uiDrops { 0 }; std::atomic<bool> uiAutoDone { false };

    void prepare (double sampleRate)
    {
        sr = (float) sampleRate; size = 1; while (size < (int64_t) (sampleRate * 34)) size <<= 1; mask = size - 1;
        ring[0].assign ((size_t) size, 0.f); ring[1].assign ((size_t) size, 0.f);
        dlSize = 1; while (dlSize < (int) (sampleRate * 2.2)) dlSize <<= 1; dl[0].assign ((size_t) dlSize, 0.f); dl[1].assign ((size_t) dlSize, 0.f);
        fl[0].assign (4096 * 2, 0.f); fl[1].assign (4096 * 2, 0.f); verb.prepare (sampleRate); reset();
    }
    void reset()
    {
        w = 0; active = false; env = 0; tail = 0; pending = false; lastWarp = false; autoLatch = false; inPeak = 0; dirtyFx = true; clearFx();
        for (auto& r : ring) std::fill (r.begin(), r.end(), 0.f); uiRate = 1; uiProg = 0; uiActive = false;
    }

    void process (float* L, float* R, int n, const Knobs& k, const Host& h)
    {
        const double bpm = clampf ((float) h.bpm, 30, 400); spb = 60.0 * sr / bpm;
        double ppq = h.playing ? h.ppq : freeBeat;
        const bool rise = k.warp && ! lastWarp, fall = ! k.warp && lastWarp; lastWarp = k.warp;
        if (fall) { autoLatch = false; if (active && ! autoRun) stop(); }
        if (! k.autoDrop) pending = false;
        if (rise && ! autoLatch && ! (active && autoRun)) { if (k.autoDrop) pending = true; else { autoRun = false; start (k, ppq, h.playing); } }

        for (int i = 0; i < n; ++i)
        {
            const float il = L[i], ir = R[i];
            ring[0][(size_t) (w & mask)] = il; ring[1][(size_t) (w & mask)] = ir; ++w;
            inPeak = std::max (inPeak * .99995f, std::max (std::fabs (il), std::fabs (ir)));

            if (pending)   // AUTO DROP espera a proxima batida
            {
                const double fr = ppq - std::floor (ppq);
                if (! h.playing || fr * spb < .035 * sr) { pending = false; autoRun = true; autoLatch = k.warp; start (k, ppq, h.playing); }
            }
            if (active || env > 0 || tail > 0)
            {
                if ((ctl++ & 15) == 0) control (k);
                float x[2] { il, ir }; render (x, k);
                if (active) { prog += 1.0 / (beats * spb); beat += 1.0 / spb; if (prog >= 1) { prog = 1; if (autoRun) { stop(); uiAutoDone = true; } } }
                else beat += 1.0 / spb;
                env = active ? std::min (1.f, env + 1 / (.004f * sr)) : std::max (0.f, env - 1 / (.006f * sr));
                const float e = env * k.mix, d = 1 - e;
                float ol = il * d + x[0] * e, orr = ir * d + x[1] * e;
                addTails (ol, orr, k); limit (ol, orr); L[i] = ol; R[i] = orr;
                if (! active && env <= 0 && tail <= 0) { clearFx(); rate = 1; }
            }
            ppq += 1.0 / spb;
        }
        freeBeat = ppq;
        uiRate = active ? (float) uiR : 1.f; uiProg = active ? (float) prog : 0.f; uiActive = active;
    }

private:
    float sr = 48000; double spb = 20000, freeBeat = 0, prog = 0, beat = 0, beats = 8, uiR = 1;
    std::vector<float> ring[2], dl[2], fl[2]; int64_t size = 1, mask = 0, w = 0, startW = 0, anchor = 0; int dlSize = 1, dlPos = 0, flPos = 0; uint32_t ctl = 0;
    bool active = false, pending = false, lastWarp = false, autoRun = false, autoLatch = false, dirtyFx = false;
    float env = 0, tail = 0, tailStep = .001f, inPeak = 0, q = 0, amt = 0, rate = 1, rateT = 1, lfoPh = 0;
    double pos = 0, lp = 0, loopLen = 1, scr = 0; float gateG = 1, gateT = 1, gateO = 1, gateOT = 1, dropG = 1, dropT = 1, scrGate = 1, scrGateT = 1; double scrSm = 0;
    Svf f1[2], f2[2], hpF[2], telH[2], telL[2], nz1, nz2; float fDry = 0, dlFb = .5f, dlLp[2] {}, dlHp[2] {}, vHp[2] {}, dlLen = 10000, dlLenT = 10000, dlIn = 0, vIn = 0;
    float crHold[2] {}, crPh = 0, nPh = 0, nPh2 = 0, rGain = 0, rGainT = 0, rFreq = 300; uint32_t rng = 0x12345678; Reverb verb;
    int stIdx = -1; double stLen = 1; int mode = 0, sub = 0; const Variant* var = nullptr; const Flavour* fla = nullptr;
    // leitura com tom preservado (WSOLA curto)
    struct Grain { double p = 0; int age = 0; } gr[2]; int grLen = 2048;

    float rnd() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return (float) (int32_t) rng / 2147483648.f; }
    void clearFx()
    {
        if (! dirtyFx) return; dirtyFx = false;
        for (auto& d : dl) std::fill (d.begin(), d.end(), 0.f);
        for (auto& d : fl) std::fill (d.begin(), d.end(), 0.f);
        verb.clear();
        for (int c = 0; c < 2; ++c) { f1[c].reset(); f2[c].reset(); hpF[c].reset(); telH[c].reset(); telL[c].reset(); dlLp[c] = dlHp[c] = vHp[c] = 0; crHold[c] = 0; }
        nz1.reset(); nz2.reset();
    }

    float rd (int c, double p) const   // leitura hermite no gravador circular
    {
        if (p < 1 || p < (double) (w - size + 8) || p > (double) w) return 0;
        const int64_t i = std::min ((int64_t) p, w - 3); if (i < 1) return 0;
        const float f = clampf ((float) (p - (double) i), 0, 2);
        const auto& r = ring[c]; const float a = r[(size_t) ((i - 1) & mask)], b = r[(size_t) (i & mask)], d = r[(size_t) ((i + 1) & mask)], e = r[(size_t) ((i + 2) & mask)];
        const float c1 = .5f * (d - a), c2 = a - 2.5f * b + 2 * d - .5f * e, c3 = .5f * (e - a) + 1.5f * (b - d); return f > 1 ? d : ((c3 * f + c2) * f + c1) * f + b;
    }

    void start (const Knobs& k, double ppq, bool playing)
    {
        if (tail > 0) { dirtyFx = true; clearFx(); }
        var = &variant (k.preset); fla = &flavour (k.preset); mode = std::clamp (k.preset, 0, 999) / 100; sub = var->sub;
        beats = tempoBeats[std::clamp (k.tempo, 0, numTempos - 1)];
        const double fr = playing ? ppq - std::floor (ppq) : 0; beat = fr; prog = fr * spb < .035 * sr ? fr / beats : 0;
        startW = w; anchor = w - (int64_t) (fr * spb); pos = (double) w - 3; rate = rateT = 1; q = amt = 0; ctl = 0; env = 0; active = true; dirtyFx = true; tail = 1; stIdx = -1; scr = 0; lfoPh = 0;
        gateG = gateT = gateO = gateOT = dropG = dropT = scrGate = scrGateT = 1; rGain = rGainT = 0; nPh = nPh2 = 0;
        loopLen = std::max (.125, (double) var->loop) * spb; while (loopLen > (double) anchor - 8 && loopLen > 256) loopLen *= .5;
        lp = std::fmod (fr * spb, loopLen); scrSm = 0; grLen = (int) (sr * .055f); gr[0] = { mode == BpmUp ? lp : pos, 0 }; gr[1] = { gr[0].p, grLen / 2 };
        tailStep = 1 / (std::max (.05f, fla->tail) * sr);
        const float dn = mode == Espaco && var->loop > 0 ? var->loop : .75f; dlLen = dlLenT = (float) std::min ((double) dlSize - 8, dn * spb);
    }
    void stop() { active = false; ++uiDrops; }

    float shape (float p, float c) const { return c < .5f ? std::pow (p, 1 + 1.2f * c) : std::pow (p, 1.6f + (c - .5f) * 5.2f); }

    void control (const Knobs& k)
    {
        const float p = (float) prog, tg = k.target; if (active) { q = shape (p, k.curve); } amt = k.fx * (.35f + .65f * q);
        lfoPh = std::fmod (lfoPh + 16 / sr, 1000.f); float r = 1; dropT = 1; const float wow = std::sin (2 * PI * .9f * lfoPh) + .5f * std::sin (2 * PI * 2.3f * lfoPh);
        switch (mode)
        {
            case BpmDown: { float qq = sub == 2 ? std::floor (q * 8 + .001f) / 8 : q; r = 1 - qq * std::min (.96f, tg); if (sub == 1) r *= 1 + .035f * q * wow; break; }
            case BpmUp: { float qq = sub == 2 ? std::floor (q * 8 + .001f) / 8 : q; r = 1 + qq * tg * 1.5f; if (sub == 1) r *= 1 + .02f * q * wow; break; }
            case TapeStop: {
                float s = std::pow (std::max (0.f, 1 - p), .6f + 1.6f * k.curve); if (sub == 3) { s = p < .7f ? std::pow (1 - p / .7f, .6f + 1.6f * k.curve) : smooth01 ((p - .7f) / .3f); }
                r = 1 - tg * (1 - s); if (sub == 1) r *= 1 + .05f * wow * (1 - s); if (sub == 2) { if (rnd() > .985f) dropT = 0; r *= 1 + .06f * wow; }
                dropT *= clampf (r * 14, 0, 1); break; }
            case Reverse: r = sub == 1 ? 1 + q * tg * 1.6f : 1 + q * (tg - .5f) * 1.2f; break;
            default: break;
        }
        rateT = std::max (0.f, r); uiR = mode == Scratch ? rateT : rateT;

        if (mode == Stutter)
        {
            static const float seq[7][8] = { {4,2,1,.5f,.25f,.25f,.125f,.125f}, {1,1,.5f,.5f,.25f,.25f,.125f,.125f}, {1,2/3.f,2/3.f,1/3.f,1/3.f,1/6.f,1/6.f,1/12.f}, {.5f,.25f,.5f,.125f,.5f,.25f,.25f,.125f}, {1,1,1,1,.5f,.5f,.25f,.125f}, {.25f,.25f,.25f,.25f,.125f,.125f,.125f,.0625f}, {1,.5f,1/3.f,.25f,1/6.f,.125f,1/12.f,.0625f} };
            const int s = std::min (7, (int) (p * 8)); if (s != stIdx) { stIdx = s; double b = seq[sub][s]; if (sub == 5) b = std::min (b, (double) var->loop * (s < 4 ? 1 : s < 7 ? .5 : .25)); while (b * spb > (double) anchor - 8 && b > .02) b *= .5; stLen = b; }
            uiR = 1 + q * tg;
        }
        // --- gate do tipo GATE
        if (mode == Gate)
        {
            static const uint16_t pat[10] = { 0xAAAA, 0x8888, 0xEB1D, 0xDDDD, 0xFFFF, 0xFFFF, 0xF0C3, 0x9292, 0xFFFF, 0xB6D5 };
            double div = 4; if (sub == 4) div = p > .5 ? 8 : 4; if (sub == 5) div = p < .34 ? 4 : p < .67 ? 8 : 16; if (sub == 9) div = p > .6 ? 8 : 4;
            const double st = beat * div; const int s = (int) st & 15; const float ph = (float) (st - std::floor (st)); const float duty = sub == 4 ? .55f : sub == 7 ? .9f : .62f - .25f * q;
            const bool on = ((pat[sub] >> (15 - s)) & 1) && ph < duty; float g = on ? (sub == 7 ? std::exp (-2.2f * ph) : 1.f) : 0.f; gateT = 1 - tg * (1 - g);
        }
        // --- gate extra do sabor
        { const float d = fla->gate * k.fx * smooth01 (p * 1.6f + .2f); const double st = beat * (p > .75 ? 8 : 4); const float ph = (float) (st - std::floor (st)); gateOT = 1 - d * (ph < .5f ? 0.f : 1.f); }

        // --- filtros do tipo FILTRO
        if (mode == Filtro)
        {
            const float lf = .5f + .5f * std::sin (2 * PI * (float) (beat * (sub == 3 ? 1.0 : 2.0)));
            float hz = 1000, res = .3f, hz2 = 1000;
            switch (sub)
            {
                case 0: hz = 20 * std::pow (300.f, q * tg); res = .25f; break;
                case 1: hz = 19000 * std::pow (.006f, q * tg); res = .2f; break;
                case 2: hz = 900 + 900 * q; res = .35f + .3f * tg; break;
                case 3: hz = 180 * std::pow (45.f, clampf (.75f * lf * tg + .35f * q, 0, 1)); res = .82f; break;
                case 4: { static const float a[5][2] = { {730,1090}, {530,1840}, {270,2290}, {570,840}, {300,870} }; const float v = (float) std::fmod (beat * .5 + 40, 5.0); const int i0 = (int) v, i1 = (i0 + 1) % 5; const float t = smooth01 ((v - (float) i0) * 1.6f - .3f); hz = a[i0][0] + (a[i1][0] - a[i0][0]) * t; hz2 = a[i0][1] + (a[i1][1] - a[i0][1]) * t; res = .84f; break; }
                case 5: hz = 25 * std::pow (260.f, q * tg); res = .55f + .3f * k.fx; break;
                default: hz = 16000 * std::pow (.02f, tg * q * (.45f + .55f * lf)); res = .45f; break;
            }
            for (int c = 0; c < 2; ++c) { f1[c].set (hz, res, sr); f2[c].set (hz2, res, sr); }
            fDry = sub == 2 || sub == 4 ? 1 - smooth01 (p * 6) * (.55f + .45f * tg) : 0;
        }
        // --- sabor
        const float hz = 18 * std::pow (150.f, clampf (fla->hp * amt * 1.5f + (mode == Riser ? .35f * q * k.target : 0), 0, 1)); for (int c = 0; c < 2; ++c) { hpF[c].set (hz, .12f, sr); telH[c].set (420, .15f, sr); telL[c].set (3000, .25f, sr); }
        // --- envio de delay e reverb
        float ds = fla->delay * amt, vs = fla->verb * amt; dlFb = .35f + .35f * fla->delay * k.fx;
        if (mode == Espaco) { const bool d = sub == 1 || sub == 2 || sub == 3, v = sub == 0 || sub == 2; if (d) { ds = std::max (ds, .25f + .75f * q); dlFb = sub == 3 ? .97f : .45f + .42f * tg; } if (v) vs = std::max (vs, .3f + .7f * q);
            dropT = 1 - tg * smooth01 (sub == 3 ? p * 4 : p * 1.05f); if (sub == 3) ds = p < .25f ? 1.f : 0.f; }
        dlIn = active ? ds : 0; vIn = active ? vs : 0;
        // --- riser
        const int rs = mode == Riser ? sub : 0; rGainT = active ? k.riser * q * (mode == Riser ? .42f : .26f) * std::min (1.f, inPeak * 1.4f + .12f) : 0; rFreq = 260 * std::pow (rs == 0 ? 26.f : 34.f, q); nz1.set (rFreq, rs == 2 ? .15f : .62f, sr); nz2.set (rFreq * 1.5f, .5f, sr);
        // --- scratch
        if (mode == Scratch) scrGateT = 1;
    }

    // leitura mantendo o tom: dois graos com busca do melhor encaixe
    float bestStart (double at, double refPos, double base, bool loop) const
    {
        const int R = (int) (sr * .006f), N = 96, st = std::max (1, (int) (sr / 12000)); float best = -1e9f; int bo = 0; auto wrap = [&] (double p) { return loop ? base + std::fmod (p + loopLen * 4, loopLen) : p; };
        for (int o = -R; o <= R; o += st * 2) { float s = 0, e = 1e-6f; for (int i = 0; i < N; ++i) { const float a = rd (0, wrap (refPos + i * st)), b = rd (0, wrap (at + o + i * st)); s += a * b; e += b * b; } s /= std::sqrt (e); if (s > best) { best = s; bo = o; } }
        return (float) bo;
    }
    void stretch (float* x, double virt, double base, bool loop)
    {
        x[0] = x[1] = 0;
        for (int g = 0; g < 2; ++g)
        {
            auto& G = gr[g];
            if (G.age >= grLen) { G.age = 0; G.p = virt + bestStart (virt, gr[1 - g].p + gr[1 - g].age, base, loop); if (! loop) G.p = std::min (G.p, (double) w - 4); }
            const float win = .5f - .5f * std::cos (2 * PI * (float) G.age / (float) grLen); double p = G.p + G.age; if (loop) p = base + std::fmod (p + loopLen * 4, loopLen); else p = std::min (p, (double) w - 1);
            for (int c = 0; c < 2; ++c) x[c] += rd (c, p) * win; ++G.age;
        }
    }

    void render (float* x, const Knobs& k)
    {
        rate += (rateT - rate) * (30 / sr); const float il = x[0], ir = x[1];
        switch (mode)
        {
            case BpmDown: case TapeStop:
            {
                pos += rate; if (sub == 3 && mode == TapeStop && prog > .7) {}
                if ((double) w - pos > (double) size - sr * 1.5) pos = (double) w - ((double) size - sr * 1.5); pos = std::min (pos, (double) w - 3);
                if (var->keepPitch) stretch (x, pos, 0, false); else for (int c = 0; c < 2; ++c) x[c] = rd (c, pos); break;
            }
            case BpmUp:
            {
                lp += rate; if (lp >= loopLen) lp -= loopLen; const double base = (double) anchor - loopLen;
                if (anchor < 300) { x[0] = il; x[1] = ir; break; }
                if (var->keepPitch) stretch (x, lp, base, true);
                else { const double xf = .004 * sr; const float a = (float) clampf ((float) ((lp - (loopLen - xf)) / xf), 0, 1); for (int c = 0; c < 2; ++c) { x[c] = rd (c, base + lp); if (a > 0) x[c] = x[c] * (1 - a) + rd (c, base + lp - loopLen) * a; } }
                break;
            }
            case Stutter:
            {
                if (anchor < 300) break;
                const double len = stLen * spb, ph = std::fmod (beat, stLen) * spb, base = (double) anchor - std::max (stLen, (double) std::ceil (stLen)) * spb; const float r = (float) (1 + q * k.target);
                const float fd = clampf ((float) std::min (ph, len - ph) / (.0016f * sr), 0, 1); for (int c = 0; c < 2; ++c) x[c] = rd (c, std::max (1.0, std::min (base + ph * r, (double) w - 3))) * fd; break;
            }
            case Reverse:
            {
                if (var->loop <= 0) { pos -= rate; const float fd = clampf ((float) (pos - 2) / 400, 0, 1); for (int c = 0; c < 2; ++c) x[c] = rd (c, pos) * fd; }
                else { const double C = var->loop, ph = std::fmod (beat, C) * spb, len = C * spb; const float fd = clampf ((float) std::min (ph, len - ph) / (.003f * sr), 0, 1); for (int c = 0; c < 2; ++c) x[c] = rd (c, (double) w - ph - ph * rate) * fd; }
                break;
            }
            case Gate: { gateG += (gateT - gateG) * (1 / (.0012f * sr)); x[0] *= gateG; x[1] *= gateG; break; }
            case Filtro:
                for (int c = 0; c < 2; ++c) { float l, b, h, l2, b2, h2, y; f1[c].run (x[c], l, b, h); f2[c].run (x[c], l2, b2, h2); const float in = x[c]; y = sub == 0 || sub == 5 ? h : sub == 2 ? b * .9f : sub == 4 ? (b + b2 * .7f) * .55f : l; x[c] = y * (1 - fDry) + in * fDry; }
                break;
            case Scratch:
            {
                if (anchor < 300) break; const float cyc = (sub == 3 ? .5f : 1.f) * (1 + 3 * q * k.target); scr += cyc / spb * (var->loop < .4f ? 1.5 : 1.0); const double ph = scr - std::floor (scr); double y = 0; float g = 1;
                switch (sub) { case 0: y = .5 - .5 * std::cos (2 * PI * ph); break;
                    case 1: y = ph < .5 ? ph * 2 : 2 - ph * 2; g = std::fabs ((float) y - .5f) > .42f ? 0.f : 1.f; break;
                    case 2: y = .5 - .5 * std::cos (2 * PI * ph); g = std::fmod (ph * 6, 1.0) < .55 ? 1.f : 0.f; break;
                    case 3: y = .5 - .35 * std::cos (2 * PI * ph) - .15 * std::cos (2 * PI * scr * 1.618); break;
                    default: y = ph < .35 ? smooth01 ((float) ph / .35f) : 1 - (ph - .35) / .65; break; }
                const double D = std::min ((double) var->loop * (.35 + 1.1 * k.target) * spb, (double) anchor - 10); scrSm += (y - scrSm) * (90.0 / sr); scrGate += (g - scrGate) * (1 / (.0015f * sr)); for (int c = 0; c < 2; ++c) x[c] = rd (c, (double) anchor - D + D * scrSm) * scrGate * 1.05f; break;
            }
            default: break;
        }
        dropG += (dropT - dropG) * (1 / (.004f * sr));
        // --- sabores: drive, bitcrush, flanger, radio, gate, HP, estereo
        const float dr = fla->drive * amt, cr = fla->crush * amt, fg = fla->flanger * amt, tel = fla->phone * std::min (1.f, amt * 1.6f); gateO += (gateOT - gateO) * (1 / (.0012f * sr));
        if (cr > .01f) { crPh += 1; if (crPh >= 1 + cr * cr * 26 * sr / 48000) { crPh = 0; const float st = std::pow (2.f, 12 - 7.5f * cr); crHold[0] = std::round (x[0] * st) / st; crHold[1] = std::round (x[1] * st) / st; } const float m = std::min (1.f, cr * 2); x[0] += (crHold[0] - x[0]) * m; x[1] += (crHold[1] - x[1]) * m; }
        fl[0][(size_t) flPos] = x[0]; fl[1][(size_t) flPos] = x[1];
        if (fg > .01f) for (int c = 0; c < 2; ++c) { const float d = sr * (.0006f + .0042f * (.5f + .5f * std::sin (2 * PI * (float) (beat * .125) + (c ? 1.4f : 0.f)))); const float rp = (float) flPos - d + 8192; const int i = (int) rp; const float fr = rp - (float) i; const float y = fl[c][(size_t) (i & 8191)] * (1 - fr) + fl[c][(size_t) ((i + 1) & 8191)] * fr; fl[c][(size_t) flPos] += y * .62f * fg; x[c] = x[c] * (1 - .3f * fg) + y * .75f * fg; }
        flPos = (flPos + 1) & 8191;
        for (int c = 0; c < 2; ++c)
        {
            if (dr > .01f) { const float g = 1 + dr * 7; x[c] = x[c] * (1 - std::min (1.f, dr * 1.4f)) + std::tanh (x[c] * g) / std::tanh (std::max (.35f, .8f * g)) * .82f * std::min (1.f, dr * 1.4f); }
            float l, b, h; if (tel > .01f) { telH[c].run (x[c], l, b, h); float y = h; telL[c].run (y, l, b, h); x[c] += (l * 1.35f - x[c]) * tel; }
            hpF[c].run (x[c], l, b, h); x[c] = h * dropG * gateO;
        }
        const float wd = fla->width * amt * .8f, mid = .5f * (x[0] + x[1]), sd = .5f * (x[0] - x[1]) * (1 + wd); x[0] = mid + sd; x[1] = mid - sd;
        // --- riser
        rGain += (rGainT - rGain) * (60 / sr);
        if (rGain > 1e-5f)
        {
            const int rs = mode == Riser ? sub : 0; float nm = rs == 1 || rs == 3 ? .25f : 1, sm = rs == 1 || rs == 3 || rs == 4 ? 1.f : 0.f; nm += fla->noise * k.fx; sm += fla->siren * k.fx;
            float l, b, h, l2, b2, h2; nz1.run (rnd(), l, b, h); nz2.run (rnd(), l2, b2, h2); const float na = (rs == 2 ? h * .5f : b) * .8f, nb = (rs == 2 ? h2 * .5f : b2) * .8f;
            const float vib = rs == 1 ? 1 + .22f * std::sin (2 * PI * (float) (beat * (1 + 3 * q))) : 1; const float base = rs == 3 ? 180 * std::pow (12.f, q) * (1 + 1.2f * (1 - (float) std::fmod (beat * 4, 1.0))) : 140 * std::pow (8.f, q * (.6f + .6f * k.target)); nPh += base * vib / sr; nPh -= std::floor (nPh); nPh2 += base * vib * 1.006f / sr; nPh2 -= std::floor (nPh2);
            const float s1 = std::sin (2 * PI * nPh) + .35f * std::sin (4 * PI * nPh) + .2f * std::sin (6 * PI * nPh), s2 = std::sin (2 * PI * nPh2) + .35f * std::sin (4 * PI * nPh2) + .2f * std::sin (6 * PI * nPh2);
            x[0] += rGain * (na * nm * 1.5f + s1 * sm * .5f); x[1] += rGain * (nb * nm * 1.5f + s2 * sm * .5f);
        }
    }

    void addTails (float& l, float& r, const Knobs& k)
    {
        if (! active) { tail -= tailStep; if (tail <= 0) { tail = 0; return; } }
        // o envio pega o som do efeito (antes da mistura)
        const float e = env, sl = l * e, srr = r * e; dlLen += (dlLenT - dlLen) * (2 / sr); float rp = (float) dlPos - dlLen + (float) dlSize; const int i = (int) rp; const float fr = rp - (float) i; const int m = dlSize - 1; float d[2];
        for (int c = 0; c < 2; ++c) d[c] = dl[c][(size_t) (i & m)] * (1 - fr) + dl[c][(size_t) ((i + 1) & m)] * fr;
        for (int c = 0; c < 2; ++c) { dlLp[c] += .42f * (d[c] - dlLp[c]); dlHp[c] += .018f * (dlLp[c] - dlHp[c]); }
        const bool fz = mode == Espaco && sub == 3; const float a0 = fz ? d[0] : dlLp[0] - dlHp[0], a1 = fz ? d[1] : dlLp[1] - dlHp[1];
        dl[0][(size_t) dlPos] = std::tanh (sl * dlIn + (fz ? a0 : a1) * dlFb); dl[1][(size_t) dlPos] = std::tanh (srr * dlIn + (fz ? a1 : a0) * dlFb); dlPos = (dlPos + 1) & m;
        vHp[0] += .03f * (sl - vHp[0]); vHp[1] += .03f * (srr - vHp[1]); float v0, v1; const bool big = mode == Espaco; verb.run ((sl - vHp[0]) * vIn, (srr - vHp[1]) * vIn, big ? .80f + .16f * k.target : .80f, .45f, v0, v1);
        const float t = tail * tail * k.mix; l += (d[0] * .72f + v0 * .8f) * t; r += (d[1] * .72f + v1 * .8f) * t;
    }

    void limit (float& l, float& r) const   // nunca passa do pico da propria musica (minimo 0 dB)
    {
        const float c = std::max (1.f, inPeak), th = c * .88f, k = c - th; auto s = [&] (float x) { const float a = std::fabs (x); if (! (a < 1e6f)) return 0.f; return a <= th ? x : std::copysign (th + k * std::tanh ((a - th) / k), x); }; const float g = std::max (env, tail); if (g <= 0) return; l = s (l); r = s (r);
    }
};
} // namespace mtw
