
#include "raylib.h"

#undef WHITE
#undef BLACK
#undef RAYWHITE
#undef GRAY
#undef DARKGRAY
#undef LIGHTGRAY
#undef RED
#undef GREEN
#undef BLUE
#undef YELLOW
#undef MAROON
#undef LIME
#undef DARKGREEN
#undef SKYBLUE
#undef DARKBLUE
#undef PURPLE
#undef VIOLET
#undef DARKPURPLE
#undef BEIGE
#undef BROWN
#undef DARKBROWN
#undef PINK
#undef MAGENTA
#undef ORANGE
#undef GOLD
#undef BLANK

#include <bits/stdc++.h>
using namespace std;
using namespace std::chrono;

// ============================== ENGINE TYPES ================================
enum ChessColor { WHITE = 0, BLACK = 1 };
enum PType      { PAWN = 1, KNIGHT, BISHOP, ROOK, QUEEN, KING };

const int MAX_PLY = 128;
const int MATE    = 32000;
const int INF     = 1000000;
enum { FLAG_EP = 1, FLAG_CASTLE = 2, FLAG_DOUBLE = 4 };

static inline int  mkPiece(int t, int c) { return t | (c << 3); }
static inline int  pcColor(int p)        { return p >> 3; }
static inline int  pcType(int p)         { return p & 7; }
static inline bool onBoard(int sq)       { return (sq & 0x88) == 0; }

const int KNIGHT_OFF[8] = { 33, 31, 18, 14, -14, -18, -31, -33 };
const int BISHOP_OFF[4] = { 17, 15, -15, -17 };
const int ROOK_OFF[4]   = { 16,  1,  -1, -16 };
const int KING_OFF[8]   = { 17, 16, 15, 1, -1, -15, -16, -17 };


struct Zobrist {
    uint64_t piece[16][128];
    uint64_t side, castle[16], ep[8];
} Z;

static uint64_t rngState = 0x9E3779B97F4A7C15ULL;
static uint64_t rnd() {
    uint64_t z = (rngState += 0x9E3779B97F4A7C15ULL);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

int castleMask[128];

void initTables() {
    for (int i = 0; i < 128; i++) castleMask[i] = 15;
    castleMask[4]   &= ~3;
    castleMask[0]   &= ~2;
    castleMask[7]   &= ~1;
    castleMask[116] &= ~12;
    castleMask[112] &= ~8;
    castleMask[119] &= ~4;
}

void initZobrist() {
    for (int p = 0; p < 16; p++)
        for (int s = 0; s < 128; s++) Z.piece[p][s] = rnd();
    Z.side = rnd();
    for (int i = 0; i < 16; i++) Z.castle[i] = rnd();
    for (int i = 0; i < 8;  i++) Z.ep[i]     = rnd();
}

struct Move {
    uint8_t from = 0, to = 0, promo = 0, flags = 0;
    Move() = default;
    Move(int f, int t, int p = 0, int fl = 0) : from(f), to(t), promo(p), flags(fl) {}
    bool operator==(const Move& o) const { return from == o.from && to == o.to && promo == o.promo; }
    bool none() const { return from == 0 && to == 0 && promo == 0 && flags == 0; }
};

struct MoveList {
    Move m[256]; int n = 0;
    void push(const Move& mv) { m[n++] = mv; }
    int size() const { return n; }
    Move& operator[](int i) { return m[i]; }
    const Move& operator[](int i) const { return m[i]; }
};

struct Undo {
    int captured = 0, capSq = -1;
    int castling = 0, ep = -1, halfmove = 0;
    uint64_t hash = 0;
};


const int PST_PAWN[64] = {
     0,  0,  0,  0,  0,  0,  0,  0,  50, 50, 50, 50, 50, 50, 50, 50,
    10, 10, 20, 30, 30, 20, 10, 10,   5,  5, 10, 25, 25, 10,  5,  5,
     0,  0,  0, 20, 20,  0,  0,  0,   5, -5,-10,  0,  0,-10, -5,  5,
     5, 10, 10,-20,-20, 10, 10,  5,   0,  0,  0,  0,  0,  0,  0,  0 };
const int PST_KNIGHT[64] = {
   -50,-40,-30,-30,-30,-30,-40,-50, -40,-20,  0,  0,  0,  0,-20,-40,
   -30,  0, 10, 15, 15, 10,  0,-30, -30,  5, 15, 20, 20, 15,  5,-30,
   -30,  0, 15, 20, 20, 15,  0,-30, -30,  5, 10, 15, 15, 10,  5,-30,
   -40,-20,  0,  5,  5,  0,-20,-40, -50,-40,-30,-30,-30,-30,-40,-50 };
const int PST_BISHOP[64] = {
   -20,-10,-10,-10,-10,-10,-10,-20, -10,  0,  0,  0,  0,  0,  0,-10,
   -10,  0,  5, 10, 10,  5,  0,-10, -10,  5,  5, 10, 10,  5,  5,-10,
   -10,  0, 10, 10, 10, 10,  0,-10, -10, 10, 10, 10, 10, 10, 10,-10,
   -10,  5,  0,  0,  0,  0,  5,-10, -20,-10,-10,-10,-10,-10,-10,-20 };
const int PST_ROOK[64] = {
     0,  0,  0,  0,  0,  0,  0,  0,   5, 10, 10, 10, 10, 10, 10,  5,
    -5,  0,  0,  0,  0,  0,  0, -5,  -5,  0,  0,  0,  0,  0,  0, -5,
    -5,  0,  0,  0,  0,  0,  0, -5,  -5,  0,  0,  0,  0,  0,  0, -5,
    -5,  0,  0,  0,  0,  0,  0, -5,   0,  0,  0,  5,  5,  0,  0,  0 };
const int PST_QUEEN[64] = {
   -20,-10,-10, -5, -5,-10,-10,-20, -10,  0,  0,  0,  0,  0,  0,-10,
   -10,  0,  5,  5,  5,  5,  0,-10,  -5,  0,  5,  5,  5,  5,  0, -5,
     0,  0,  5,  5,  5,  5,  0, -5, -10,  5,  5,  5,  5,  5,  0,-10,
   -10,  0,  5,  0,  0,  0,  0,-10, -20,-10,-10, -5, -5,-10,-10,-20 };
const int PST_KING_MG[64] = {
   -30,-40,-40,-50,-50,-40,-40,-30, -30,-40,-40,-50,-50,-40,-40,-30,
   -30,-40,-40,-50,-50,-40,-40,-30, -30,-40,-40,-50,-50,-40,-40,-30,
   -20,-30,-30,-40,-40,-30,-30,-20, -10,-20,-20,-20,-20,-20,-20,-10,
    20, 20,  0,  0,  0,  0, 20, 20,   20, 30, 10,  0,  0, 10, 30, 20 };
const int PST_KING_EG[64] = {
   -50,-40,-30,-20,-20,-30,-40,-50, -30,-20,-10,  0,  0,-10,-20,-30,
   -30,-10, 20, 30, 30, 20,-10,-30, -30,-10, 30, 40, 40, 30,-10,-30,
   -30,-10, 30, 40, 40, 30,-10,-30, -30,-10, 20, 30, 30, 20,-10,-30,
   -30,-30,  0,  0,  0,  0,-30,-30, -50,-30,-30,-30,-30,-30,-30,-50 };

const int MG_VALUE[7] = { 0, 100, 320, 330, 500, 900, 0 };
const int EG_VALUE[7] = { 0, 120, 300, 320, 530, 950, 0 };
const int* MG_PST[7] = { nullptr, PST_PAWN, PST_KNIGHT, PST_BISHOP, PST_ROOK, PST_QUEEN, PST_KING_MG };
const int* EG_PST[7] = { nullptr, PST_PAWN, PST_KNIGHT, PST_BISHOP, PST_ROOK, PST_QUEEN, PST_KING_EG };


struct Board {
    int  b[128] = {0};
    int  side = WHITE;
    int  castling = 0;
    int  ep = -1;
    int  halfmove = 0;
    int  fullmove = 1;
    int  kingSq[2] = { -1, -1 };
    uint64_t hash = 0;

    Board() { setFen("rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1"); }

    bool setFen(const string& fen) {
        memset(b, 0, sizeof(b));
        kingSq[0] = kingSq[1] = -1;
        int i = 0, rank = 7, file = 0;
        while (i < (int)fen.size() && fen[i] != ' ') {
            char c = fen[i++];
            if (c == '/') { rank--; file = 0; }
            else if (isdigit(c)) file += c - '0';
            else {
                int col = isupper(c) ? WHITE : BLACK;
                int type;
                switch (tolower(c)) {
                    case 'p': type = PAWN;   break;
                    case 'n': type = KNIGHT; break;
                    case 'b': type = BISHOP; break;
                    case 'r': type = ROOK;   break;
                    case 'q': type = QUEEN;  break;
                    case 'k': type = KING;   break;
                    default: return false;
                }
                int sq = rank * 16 + file++;
                b[sq] = mkPiece(type, col);
                if (type == KING) kingSq[col] = sq;
            }
        }
        auto skip = [&]() { while (i < (int)fen.size() && fen[i] == ' ') i++; };
        skip();
        if (i < (int)fen.size()) side = (fen[i] == 'b') ? BLACK : WHITE;
        i++;
        skip();
        castling = 0;
        while (i < (int)fen.size() && fen[i] != ' ') {
            char c = fen[i++];
            if      (c == 'K') castling |= 1;
            else if (c == 'Q') castling |= 2;
            else if (c == 'k') castling |= 4;
            else if (c == 'q') castling |= 8;
        }
        skip();
        ep = -1;
        if (i + 1 < (int)fen.size() && fen[i] != '-' && fen[i] != ' ')
            { ep = (fen[i + 1] - '1') * 16 + (fen[i] - 'a'); i += 2; }
        else if (i < (int)fen.size() && fen[i] == '-') i++;
        skip();
        halfmove = 0;
        while (i < (int)fen.size() && isdigit(fen[i])) halfmove = halfmove * 10 + (fen[i++] - '0');
        skip();
        fullmove = 1;
        while (i < (int)fen.size() && isdigit(fen[i])) fullmove = fullmove * 10 + (fen[i++] - '0');
        computeHash();
        return true;
    }

    void computeHash() {
        hash = 0;
        for (int sq = 0; sq < 128; sq++) {
            if (sq & 0x88) { sq += 7; continue; }
            if (b[sq]) hash ^= Z.piece[b[sq]][sq];
        }
        if (side == BLACK) hash ^= Z.side;
        hash ^= Z.castle[castling];
        if (ep != -1) hash ^= Z.ep[ep & 7];
    }

    bool isAttacked(int sq, int by) const {
        if (by == WHITE) {
            int t = sq - 15; if (onBoard(t) && b[t] == mkPiece(PAWN, WHITE)) return true;
            t = sq - 17;     if (onBoard(t) && b[t] == mkPiece(PAWN, WHITE)) return true;
        } else {
            int t = sq + 15; if (onBoard(t) && b[t] == mkPiece(PAWN, BLACK)) return true;
            t = sq + 17;     if (onBoard(t) && b[t] == mkPiece(PAWN, BLACK)) return true;
        }
        for (int d : KNIGHT_OFF) {
            int t = sq + d; if (onBoard(t) && b[t] == mkPiece(KNIGHT, by)) return true;
        }
        for (int d : KING_OFF) {
            int t = sq + d; if (onBoard(t) && b[t] == mkPiece(KING, by)) return true;
        }
        for (int d : BISHOP_OFF) {
            int t = sq + d;
            while (onBoard(t)) {
                int p = b[t];
                if (p) {
                    if (pcColor(p) == by && (pcType(p) == BISHOP || pcType(p) == QUEEN)) return true;
                    break;
                }
                t += d;
            }
        }
        for (int d : ROOK_OFF) {
            int t = sq + d;
            while (onBoard(t)) {
                int p = b[t];
                if (p) {
                    if (pcColor(p) == by && (pcType(p) == ROOK || pcType(p) == QUEEN)) return true;
                    break;
                }
                t += d;
            }
        }
        return false;
    }

    bool inCheck(int c) const { return isAttacked(kingSq[c], c ^ 1); }

    void addPromos(MoveList& out, int from, int to) const {
        out.push(Move(from, to, QUEEN));
        out.push(Move(from, to, ROOK));
        out.push(Move(from, to, BISHOP));
        out.push(Move(from, to, KNIGHT));
    }

    void genPseudo(MoveList& out, bool capsOnly = false) const {
        int us = side, them = us ^ 1;
        for (int sq = 0; sq < 128; sq++) {
            if (sq & 0x88) { sq += 7; continue; }
            int pc = b[sq];
            if (!pc || pcColor(pc) != us) continue;
            int t = pcType(pc);

            if (t == PAWN) {
                int fwd = (us == WHITE) ? 16 : -16;
                int promoRank = (us == WHITE) ? 7 : 0;
                int r = sq >> 4;

                int to = sq + fwd;
                if (onBoard(to) && !b[to]) {
                    if ((to >> 4) == promoRank) addPromos(out, sq, to);
                    else if (!capsOnly) {
                        out.push(Move(sq, to));
                        if (r == (us == WHITE ? 1 : 6)) {
                            int to2 = sq + 2 * fwd;
                            if (!b[to2]) out.push(Move(sq, to2, 0, FLAG_DOUBLE));
                        }
                    }
                }
                int caps[2] = { (us == WHITE) ? 15 : -15, (us == WHITE) ? 17 : -17 };
                for (int k = 0; k < 2; k++) {
                    int cto = sq + caps[k];
                    if (!onBoard(cto)) continue;
                    if (b[cto] && pcColor(b[cto]) == them) {
                        if ((cto >> 4) == promoRank) addPromos(out, sq, cto);
                        else out.push(Move(sq, cto));
                    } else if (cto == ep && ep != -1) {
                        out.push(Move(sq, cto, 0, FLAG_EP));
                    }
                }
            }
            else if (t == KNIGHT) {
                for (int d : KNIGHT_OFF) {
                    int to = sq + d;
                    if (!onBoard(to)) continue;
                    if (b[to] && pcColor(b[to]) == us) continue;
                    if (capsOnly && !b[to]) continue;
                    out.push(Move(sq, to));
                }
            }
            else if (t == BISHOP || t == ROOK || t == QUEEN) {
                const int* offs; int cnt;
                if (t == BISHOP) { offs = BISHOP_OFF; cnt = 4; }
                else if (t == ROOK) { offs = ROOK_OFF; cnt = 4; }
                else { offs = KING_OFF; cnt = 8; }
                for (int k = 0; k < cnt; k++) {
                    int d = offs[k];
                    int to = sq + d;
                    while (onBoard(to)) {
                        if (b[to]) {
                            if (pcColor(b[to]) == them) out.push(Move(sq, to));
                            break;
                        }
                        if (!capsOnly) out.push(Move(sq, to));
                        to += d;
                    }
                }
            }
            else if (t == KING) {
                for (int d : KING_OFF) {
                    int to = sq + d;
                    if (!onBoard(to)) continue;
                    if (b[to] && pcColor(b[to]) == us) continue;
                    if (capsOnly && !b[to]) continue;
                    out.push(Move(sq, to));
                }
                if (!capsOnly) {
                    if (us == WHITE) {
                        if ((castling & 1) && !b[5] && !b[6] && !isAttacked(4, BLACK) && !isAttacked(5, BLACK) && !isAttacked(6, BLACK))
                            out.push(Move(4, 6, 0, FLAG_CASTLE));
                        if ((castling & 2) && !b[3] && !b[2] && !b[1] && !isAttacked(4, BLACK) && !isAttacked(3, BLACK) && !isAttacked(2, BLACK))
                            out.push(Move(4, 2, 0, FLAG_CASTLE));
                    } else {
                        if ((castling & 4) && !b[117] && !b[118] && !isAttacked(116, WHITE) && !isAttacked(117, WHITE) && !isAttacked(118, WHITE))
                            out.push(Move(116, 118, 0, FLAG_CASTLE));
                        if ((castling & 8) && !b[115] && !b[114] && !b[113] && !isAttacked(116, WHITE) && !isAttacked(115, WHITE) && !isAttacked(114, WHITE))
                            out.push(Move(116, 114, 0, FLAG_CASTLE));
                    }
                }
            }
        }
    }

    bool makeMove(const Move& m, Undo& u) {
        u.hash = hash;
        u.castling = castling;
        u.ep = ep;
        u.halfmove = halfmove;
        u.captured = 0;
        u.capSq = -1;

        int pc = b[m.from];
        int t = pcType(pc);
        int us = pcColor(pc);

        int cap = b[m.to];
        if (m.flags & FLAG_EP) cap = b[m.to + (us == WHITE ? -16 : 16)];

        if (m.flags & FLAG_EP) {
            int capSq = m.to + (us == WHITE ? -16 : 16);
            u.captured = b[capSq]; u.capSq = capSq;
            hash ^= Z.piece[b[capSq]][capSq];
            b[capSq] = 0;
        } else if (cap) {
            u.captured = cap; u.capSq = m.to;
            hash ^= Z.piece[cap][m.to];
        }

        hash ^= Z.castle[castling];
        hash ^= Z.piece[pc][m.from];
        if (cap) hash ^= Z.piece[cap][m.to];
        b[m.from] = 0;

        int placed = pc;
        if (m.promo) placed = mkPiece(m.promo, us);
        b[m.to] = placed;
        hash ^= Z.piece[placed][m.to];

        if (ep != -1) hash ^= Z.ep[ep & 7];
        ep = -1;
        if (m.flags & FLAG_DOUBLE) {
            ep = m.from + (us == WHITE ? 16 : -16);
            hash ^= Z.ep[ep & 7];
        }

        castling &= castleMask[m.from];
        castling &= castleMask[m.to];
        hash ^= Z.castle[castling];

        if (t == KING) kingSq[us] = m.to;

        if (m.flags & FLAG_CASTLE) {
            if (m.to == 6) {
                b[5] = b[7]; b[7] = 0;
                hash ^= Z.piece[b[5]][5] ^ Z.piece[b[5]][7];
            } else if (m.to == 2) {
                b[3] = b[0]; b[0] = 0;
                hash ^= Z.piece[b[3]][3] ^ Z.piece[b[3]][0];
            } else if (m.to == 118) {
                b[117] = b[119]; b[119] = 0;
                hash ^= Z.piece[b[117]][117] ^ Z.piece[b[117]][119];
            } else if (m.to == 114) {
                b[115] = b[112]; b[112] = 0;
                hash ^= Z.piece[b[115]][115] ^ Z.piece[b[115]][112];
            }
        }

        if (t == PAWN || cap) halfmove = 0; else halfmove++;
        if (us == BLACK) fullmove++;
        side ^= 1;
        hash ^= Z.side;

    
        if (inCheck(us)) {
            unmakeMove(m, u);
            return false;
        }
        return true;
    }

    void unmakeMove(const Move& m, const Undo& u) {
        side ^= 1;
        int us = side;
        int pc = b[m.to];
        b[m.from] = (m.promo ? mkPiece(PAWN, us) : pc);
        b[m.to] = 0;

        if (u.captured) b[u.capSq] = u.captured;

        if (m.flags & FLAG_CASTLE) {
            if (m.to == 6) { b[7] = b[5]; b[5] = 0; }
            else if (m.to == 2) { b[0] = b[3]; b[3] = 0; }
            else if (m.to == 118) { b[119] = b[117]; b[117] = 0; }
            else if (m.to == 114) { b[112] = b[115]; b[115] = 0; }
        }

        if (pcType(pc) == KING) kingSq[us] = m.from;

        castling = u.castling;
        ep = u.ep;
        halfmove = u.halfmove;
        hash = u.hash;
        if (us == BLACK) fullmove--;
    }

    void genLegal(MoveList& out) const {
        MoveList pseudo;
        genPseudo(pseudo);
        Board* self = const_cast<Board*>(this);
        for (int i = 0; i < pseudo.size(); i++) {
            Undo save;
            if (self->makeMove(pseudo[i], save)) {
                out.push(pseudo[i]);
                self->unmakeMove(pseudo[i], save);
            }
        }
    }
};


static inline int visTableIdx(int sq) {
    int r = sq >> 4, f = sq & 7;
    return (7 - r) * 8 + f;
}


int evaluate(Board& b) {
    int mg[2] = {0, 0}, eg[2] = {0, 0};
    int bishops[2] = {0, 0};
    int pawnFiles[2][8] = {{0}};
    int phase = 0;

    for (int sq = 0; sq < 128; sq++) {
        if (sq & 0x88) { sq += 7; continue; }
        int p = b.b[sq];
        if (!p) continue;
        int c = pcColor(p), t = pcType(p);
        int idx = (c == WHITE) ? visTableIdx(sq) : visTableIdx(sq ^ 0x70);
        mg[c] += MG_VALUE[t] + MG_PST[t][idx];
        eg[c] += EG_VALUE[t] + EG_PST[t][idx];
        if (t == BISHOP) bishops[c]++;
        if (t == PAWN)   pawnFiles[c][sq & 7]++;
        if (t == KNIGHT || t == BISHOP) phase += 1;
        else if (t == ROOK) phase += 2;
        else if (t == QUEEN) phase += 4;
    }

    if (bishops[WHITE] >= 2) { mg[WHITE] += 30; eg[WHITE] += 50; }
    if (bishops[BLACK] >= 2) { mg[BLACK] += 30; eg[BLACK] += 50; }

    for (int f = 0; f < 8; f++) {
        if (pawnFiles[WHITE][f] > 1) { mg[WHITE] -= 10 * (pawnFiles[WHITE][f] - 1); eg[WHITE] -= 15 * (pawnFiles[WHITE][f] - 1); }
        if (pawnFiles[BLACK][f] > 1) { mg[BLACK] -= 10 * (pawnFiles[BLACK][f] - 1); eg[BLACK] -= 15 * (pawnFiles[BLACK][f] - 1); }
        bool wIso = pawnFiles[WHITE][f] > 0 &&
            (f == 0 || pawnFiles[WHITE][f - 1] == 0) &&
            (f == 7 || pawnFiles[WHITE][f + 1] == 0);
        if (wIso) { mg[WHITE] -= 12; eg[WHITE] -= 18; }
        bool bIso = pawnFiles[BLACK][f] > 0 &&
            (f == 0 || pawnFiles[BLACK][f - 1] == 0) &&
            (f == 7 || pawnFiles[BLACK][f + 1] == 0);
        if (bIso) { mg[BLACK] -= 12; eg[BLACK] -= 18; }
    }

    for (int sq = 0; sq < 128; sq++) {
        if (sq & 0x88) { sq += 7; continue; }
        int p = b.b[sq];
        if (!p || pcType(p) != PAWN) continue;
        int c = pcColor(p);
        int r = sq >> 4, f = sq & 7;
        bool passed = true;
        for (int rr = 0; rr < 8; rr++) {
            if (rr == r) continue;
            bool ahead = (c == WHITE) ? (rr > r) : (rr < r);
            if (!ahead) continue;
            for (int ff = max(0, f - 1); ff <= min(7, f + 1); ff++) {
                if (b.b[rr * 16 + ff] == mkPiece(PAWN, c ^ 1)) { passed = false; break; }
            }
            if (!passed) break;
        }
        if (passed) {
            int adv = c == WHITE ? r : (7 - r);
            mg[c] += 10 + adv * 5;
            eg[c] += 20 + adv * 15;
        }
    }

    int score = 0;
    if (phase > 24) phase = 24;
    for (int c = 0; c < 2; c++) {
        int s = (mg[c] * phase + eg[c] * (24 - phase)) / 24;
        score += (c == WHITE) ? s : -s;
    }
    return b.side == WHITE ? score : -score;
}


struct TTEntry {
    uint64_t key = 0;
    int32_t  score = 0;
    Move     move;
    int8_t   depth = 0;
    int8_t   flag = 0;
};
vector<TTEntry> tt(1 << 20);

struct Search {
    Board& b;
    uint64_t nodes = 0;
    Move bestMove;
    int bestScore = 0;
    Move killers[MAX_PLY][2];
    int  history[2][128][128] = {};
    bool stopped = false;
    chrono::steady_clock::time_point startT;
    int maxMs = 1000;

    Search(Board& board) : b(board) {}

    bool timeUp() {
        if (nodes % 2048 == 0)
            return duration_cast<milliseconds>(steady_clock::now() - startT).count() >= maxMs;
        return false;
    }

    int scoreMove(const Move& m, const Move& ttMove) {
        if (m == ttMove) return 1000000;
        int cap = b.b[m.to];
        if (m.flags & FLAG_EP) return 900000 + 100;
        if (cap) {
            int attacker = pcType(b.b[m.from]);
            int victim   = pcType(cap);
            return 900000 + victim * 10 - attacker;
        }
        if (m.promo) return 800000 + MG_VALUE[m.promo];
        for (int k = 0; k < 2; k++)
            if (killers[0][k] == m) return 700000;
        return history[b.side][m.from][m.to];
    }

    int quiesce(int alpha, int beta) {
        nodes++;
        if (timeUp()) { stopped = true; return 0; }
        int standPat = evaluate(b);
        if (standPat >= beta) return beta;
        if (standPat > alpha) alpha = standPat;
        MoveList ml;
        b.genPseudo(ml, true);
        for (int i = 0; i < ml.size(); i++) {
            int bestIdx = i, bestSc = -1;
            for (int j = i; j < ml.size(); j++) {
                int sc = scoreMove(ml[j], Move());
                if (sc > bestSc) { bestSc = sc; bestIdx = j; }
            }
            swap(ml[i], ml[bestIdx]);
            Undo u;
            if (!b.makeMove(ml[i], u)) continue;
            int score = -quiesce(-beta, -alpha);
            b.unmakeMove(ml[i], u);
            if (stopped) return 0;
            if (score >= beta) return beta;
            if (score > alpha) alpha = score;
        }
        return alpha;
    }

    int negamax(int depth, int alpha, int beta, int ply) {
        if (timeUp()) { stopped = true; return 0; }
        nodes++;

        if (ply > 0 && (b.halfmove >= 100)) return 0;
        bool inChk = b.inCheck(b.side);
        if (inChk) depth++;
        if (depth <= 0) return quiesce(alpha, beta);

        uint64_t key = b.hash;
        TTEntry& e = tt[key & (tt.size() - 1)];
        Move ttMove;
        if (e.key == key) {
            ttMove = e.move;
            if (ply > 0 && e.depth >= depth) {
                if (e.flag == 0) return e.score;
                if (e.flag == 1 && e.score >= beta) return e.score;
                if (e.flag == 2 && e.score <= alpha) return e.score;
            }
        }

        if (ply > 0 && !inChk && depth >= 3) {
            uint64_t oh = b.hash;
            int oep = b.ep, ocast = b.castling;
            int ohalf = b.halfmove;
            int osd = b.side;
            b.side ^= 1;
            b.hash ^= Z.side;
            if (b.ep != -1) { b.hash ^= Z.ep[b.ep & 7]; b.ep = -1; }
            int score = -negamax(depth - 3, -beta, -beta + 1, ply + 1);
            b.side = osd;
            b.hash = oh;
            b.ep = oep;
            b.castling = ocast;
            b.halfmove = ohalf;
            if (stopped) return 0;
            if (score >= beta) return beta;
        }

        MoveList ml;
        b.genPseudo(ml);
        for (int i = 0; i < ml.size(); i++) {
            int bestIdx = i, bestSc = -1;
            for (int j = i; j < ml.size(); j++) {
                int sc = scoreMove(ml[j], ttMove);
                if (sc > bestSc) { bestSc = sc; bestIdx = j; }
            }
            swap(ml[i], ml[bestIdx]);
        }

        int legal = 0;
        int origAlpha = alpha;
        Move bestLocal;
        bool first = true;

        for (int i = 0; i < ml.size(); i++) {
            Undo u;
            if (!b.makeMove(ml[i], u)) continue;
            legal++;

            int score;
            if (first) {
                score = -negamax(depth - 1, -beta, -alpha, ply + 1);
                first = false;
            } else {
                int reduction = 0;
                if (depth >= 3 && legal > 3 && !b.inCheck(b.side ^ 1) && !(ml[i].promo)) reduction = 1;
                score = -negamax(depth - 1 - reduction, -alpha - 1, -alpha, ply + 1);
                if (score > alpha && score < beta)
                    score = -negamax(depth - 1, -beta, -alpha, ply + 1);
            }
            b.unmakeMove(ml[i], u);
            if (stopped) return 0;

            if (score > alpha) {
                alpha = score;
                bestLocal = ml[i];
                if (score >= beta) {
                    if (!b.b[ml[i].to] && !(ml[i].flags & FLAG_EP)) {
                        killers[0][1] = killers[0][0];
                        killers[0][0] = ml[i];
                        history[b.side][ml[i].from][ml[i].to] += depth * depth;
                    }
                    break;
                }
            }
        }

        if (legal == 0) return inChk ? -MATE + ply : 0;

        e.key = key;
        e.depth = depth;
        e.move  = bestLocal;
        e.score = alpha;
        if (alpha <= origAlpha) e.flag = 2;
        else if (alpha >= beta)  e.flag = 1;
        else                     e.flag = 0;
        return alpha;
    }

    Move findBestMove(int maxDepth, int ms) {
        startT = steady_clock::now();
        maxMs = ms;
        nodes = 0;
        stopped = false;
        memset(history, 0, sizeof(history));
        for (int i = 0; i < MAX_PLY; i++) killers[i][0] = killers[i][1] = Move();

        MoveList ml;
        b.genLegal(ml);
        if (ml.size() == 0) return Move();
        bestMove = ml[0];

        for (int d = 1; d <= maxDepth; d++) {
            int score = negamax(d, -INF, INF, 0);
            if (stopped) break;
            bestScore = score;
            if (abs(score) > MATE - MAX_PLY) break;
        }
        return bestMove;
    }
};

const int W = 1200, H = 720;
const int BX = 20, BY = 20, SQ = 80, BSIZE = SQ * 8;
const int PX = BX + BSIZE + 20, PY = BY, PW = W - PX - 20, PH = BSIZE;

const Color C_LIGHT   = {240, 217, 181, 255};
const Color C_DARK    = {181, 136,  99, 255};
const Color C_SEL     = {130, 200, 100, 170};
const Color C_LAST    = {255, 220, 100, 120};
const Color C_CHECK   = {220,  50,  50, 150};
const Color C_BG      = { 24,  28,  34, 255};
const Color C_PANEL   = { 40,  46,  54, 255};
const Color C_PANEL_2 = { 52,  60,  70, 255};
const Color C_ACCENT  = {110, 180, 110, 255};
const Color C_TEXT    = {235, 235, 235, 255};
const Color C_DIM     = {140, 148, 160, 255};


static constexpr int SB_W         = 8;    // visual width of scrollbar
static constexpr int SB_M         = 4;    // margin from panel right edge
static constexpr int SB_MIN_THUMB = 24;   // minimum thumb height


static RenderTexture2D canvas;
static float vScale = 1.0f, vOffX = 0.0f, vOffY = 0.0f;

static void updateVirtualTransform() {
    int sw = GetScreenWidth();
    int sh = GetScreenHeight();
    if (sw <= 0 || sh <= 0) { vScale = 1.0f; vOffX = 0; vOffY = 0; return; }
    vScale = fminf((float)sw / (float)W, (float)sh / (float)H);
    vOffX  = ((float)sw - W * vScale) * 0.5f;
    vOffY  = ((float)sh - H * vScale) * 0.5f;
}

static Vector2 GetVirtualMouse() {
    if (vScale <= 0.0f) return { -100000.0f, -100000.0f };
    Vector2 m = GetMousePosition();
    int sw = GetScreenWidth();
    const float bw = 44.0f, bh = 32.0f, pad = 8.0f;
    Rectangle ctrl = { (float)sw - bw * 3.0f - pad, pad, bw * 3.0f, bh };
    if (CheckCollisionPointRec(m, ctrl)) return { -100000.0f, -100000.0f };
    return { (m.x - vOffX) / vScale, (m.y - vOffY) / vScale };
}

static void drawWindowControls(bool& shouldClose) {
    int sw = GetScreenWidth();
    const float bw = 44.0f, bh = 32.0f, pad = 8.0f;
    float x = (float)sw - bw * 3.0f - pad;
    float y = pad;

    Vector2 m = GetMousePosition();

    Rectangle rMin = { x,         y, bw, bh };
    Rectangle rMax = { x + bw,    y, bw, bh };
    Rectangle rCls = { x + bw*2,  y, bw, bh };

    Color cBase   = { 40,  46,  54, 235 };
    Color cHover  = { 72,  82,  94, 245 };
    Color cClose  = { 170, 45,  45, 235 };
    Color cCloseH = { 215, 60,  60, 245 };
    Color glyph   = { 235, 235, 235, 255 };
    Color border  = { 80,  88,  98, 220 };

    auto drawBtnBg = [&](Rectangle r, bool isClose) {
        bool h = CheckCollisionPointRec(m, r);
        Color bg = isClose ? (h ? cCloseH : cClose) : (h ? cHover : cBase);
        DrawRectangleRec(r, bg);
        DrawRectangleLinesEx(r, 1.0f, border);
    };
    drawBtnBg(rMin, false);
    drawBtnBg(rMax, false);
    drawBtnBg(rCls, true);

    DrawRectangle((int)(rMin.x + 14), (int)(rMin.y + bh * 0.5f),
                  (int)(bw - 28), 2, glyph);

    if (IsWindowState(FLAG_WINDOW_MAXIMIZED)) {
        DrawRectangleLinesEx({ rMax.x + 12, rMax.y + 14, 12, 10 }, 1.5f, glyph);
        DrawRectangleLinesEx({ rMax.x + 16, rMax.y + 10, 12, 10 }, 1.5f, glyph);
    } else {
        DrawRectangleLinesEx({ rMax.x + 14, rMax.y + 10, 14, 12 }, 1.5f, glyph);
    }

    float cx1 = rCls.x + 14,  cy1 = rCls.y + 10;
    float cx2 = rCls.x + bw - 14, cy2 = rCls.y + bh - 10;
    DrawLineEx({ cx1, cy1 }, { cx2, cy2 }, 2.0f, glyph);
    DrawLineEx({ cx2, cy1 }, { cx1, cy2 }, 2.0f, glyph);

    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        if      (CheckCollisionPointRec(m, rMin)) MinimizeWindow();
        else if (CheckCollisionPointRec(m, rMax)) {
            if (IsWindowState(FLAG_WINDOW_MAXIMIZED))
                ClearWindowState(FLAG_WINDOW_MAXIMIZED);
            else
                SetWindowState(FLAG_WINDOW_MAXIMIZED);
        }
        else if (CheckCollisionPointRec(m, rCls)) shouldClose = true;
    }
}

enum Screen   { MENU, PLAYING, GAMEOVER };
enum GameMode { PVP, PVC };

Font uiFont;
bool fontOK = false;

Font loadFont() {
    const char* paths[] = {
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf",
        "/System/Library/Fonts/Helvetica.ttc",
        "/System/Library/Fonts/Supplemental/Arial.ttf",
        "C:/Windows/Fonts/segoeui.ttf",
        "C:/Windows/Fonts/arial.ttf",
    };
    for (auto p : paths) {
        if (FileExists(p)) {
            Font f = LoadFontEx(p, 64, NULL, 0);
            if (f.texture.id != 0) { fontOK = true; return f; }
        }
    }
    return GetFontDefault();
}

void DrawTextS(const char* t, float x, float y, float sz, Color c) {
    DrawTextEx(uiFont, t, {x, y}, sz, sz / 20.0f, c);
}
float TextW(const char* t, float sz) {
    return MeasureTextEx(uiFont, t, sz, sz / 20.0f).x;
}
void DrawTextC(const char* t, float cx, float y, float sz, Color c) {
    DrawTextS(t, cx - TextW(t, sz) / 2, y, sz, c);
}
void drawEllipseOutline(float cx, float cy, float rx, float ry, Color c, float th = 1.5f) {
    const int N = 32;
    Vector2 prev = { cx + rx, cy };
    for (int i = 1; i <= N; i++) {
        float a = 2.0f * PI * i / N;
        Vector2 p = { cx + rx * cosf(a), cy + ry * sinf(a) };
        DrawLineEx(prev, p, th, c);
        prev = p;
    }
}
void ellipseFillOutline(float cx, float cy, float rx, float ry, Color fill, Color outline) {
    DrawEllipse((int)cx, (int)cy, rx, ry, fill);
    drawEllipseOutline(cx, cy, rx, ry, outline, 1.5f);
}
void polyFillOutline(const Vector2* pts, int n, Color fill, Color outline) {
    for (int i = 1; i < n - 1; i++) DrawTriangle(pts[0], pts[i], pts[i + 1], fill);
    for (int i = 0; i < n; i++) DrawLineEx(pts[i], pts[(i + 1) % n], 1.5f, outline);
}


void drawPawn(float cx, float cy, float s, Color fill, Color outline) {
    ellipseFillOutline(cx, cy + 0.30f * s, 0.20f * s, 0.05f * s, fill, outline);
    Vector2 body[4] = {
        { cx - 0.10f * s, cy + 0.28f * s },
        { cx - 0.06f * s, cy - 0.05f * s },
        { cx + 0.06f * s, cy - 0.05f * s },
        { cx + 0.10f * s, cy + 0.28f * s }
    };
    polyFillOutline(body, 4, fill, outline);
    DrawCircleV({ cx, cy - 0.17f * s }, 0.13f * s, fill);
    DrawRing({ cx, cy - 0.17f * s }, 0.115f * s, 0.13f * s, 0, 360, 32, outline);
}
void drawRook(float cx, float cy, float s, Color fill, Color outline) {
    ellipseFillOutline(cx, cy + 0.32f * s, 0.22f * s, 0.05f * s, fill, outline);
    Rectangle body = { cx - 0.16f * s, cy - 0.15f * s, 0.32f * s, 0.45f * s };
    DrawRectangleRec(body, fill);
    DrawRectangleLinesEx(body, 1.5f, outline);
    Rectangle top = { cx - 0.20f * s, cy - 0.25f * s, 0.40f * s, 0.12f * s };
    DrawRectangleRec(top, fill);
    DrawRectangleLinesEx(top, 1.5f, outline);
    for (int i = -1; i <= 1; i++) {
        float mx = cx + i * 0.14f * s;
        Rectangle m = { mx - 0.045f * s, cy - 0.35f * s, 0.09f * s, 0.11f * s };
        DrawRectangleRec(m, fill);
        DrawRectangleLinesEx(m, 1.5f, outline);
    }
}
void drawKnight(float cx, float cy, float s, Color fill, Color outline) {
    ellipseFillOutline(cx, cy + 0.32f * s, 0.22f * s, 0.05f * s, fill, outline);
    Vector2 body[4] = {
        { cx - 0.14f * s, cy + 0.30f * s },
        { cx + 0.14f * s, cy + 0.30f * s },
        { cx + 0.08f * s, cy - 0.05f * s },
        { cx - 0.10f * s, cy - 0.05f * s }
    };
    polyFillOutline(body, 4, fill, outline);
    Vector2 head[6] = {
        { cx - 0.10f * s, cy - 0.05f * s },
        { cx - 0.15f * s, cy - 0.18f * s },
        { cx - 0.05f * s, cy - 0.28f * s },
        { cx + 0.05f * s, cy - 0.28f * s },
        { cx + 0.10f * s, cy - 0.18f * s },
        { cx + 0.08f * s, cy - 0.05f * s }
    };
    polyFillOutline(head, 6, fill, outline);
    Vector2 snout[3] = {
        { cx - 0.15f * s, cy - 0.16f * s },
        { cx - 0.26f * s, cy - 0.10f * s },
        { cx - 0.14f * s, cy - 0.06f * s }
    };
    polyFillOutline(snout, 3, fill, outline);
    Vector2 ear[3] = {
        { cx - 0.02f * s, cy - 0.26f * s },
        { cx + 0.02f * s, cy - 0.36f * s },
        { cx + 0.06f * s, cy - 0.26f * s }
    };
    polyFillOutline(ear, 3, fill, outline);
    DrawCircleV({ cx - 0.04f * s, cy - 0.18f * s }, 0.018f * s, outline);
}
void drawBishop(float cx, float cy, float s, Color fill, Color outline) {
    ellipseFillOutline(cx, cy + 0.32f * s, 0.20f * s, 0.05f * s, fill, outline);
    Vector2 body[4] = {
        { cx - 0.15f * s, cy + 0.30f * s },
        { cx + 0.15f * s, cy + 0.30f * s },
        { cx + 0.05f * s, cy + 0.02f * s },
        { cx - 0.05f * s, cy + 0.02f * s }
    };
    polyFillOutline(body, 4, fill, outline);
    ellipseFillOutline(cx, cy + 0.02f * s, 0.10f * s, 0.03f * s, fill, outline);
    DrawCircleV({ cx, cy - 0.10f * s }, 0.11f * s, fill);
    DrawRing({ cx, cy - 0.10f * s }, 0.10f * s, 0.11f * s, 0, 360, 32, outline);
    DrawCircleV({ cx, cy - 0.22f * s }, 0.045f * s, fill);
    DrawRing({ cx, cy - 0.22f * s }, 0.035f * s, 0.045f * s, 0, 360, 24, outline);
}
void drawQueen(float cx, float cy, float s, Color fill, Color outline) {
    ellipseFillOutline(cx, cy + 0.32f * s, 0.24f * s, 0.06f * s, fill, outline);
    Vector2 body[4] = {
        { cx - 0.18f * s, cy + 0.30f * s },
        { cx + 0.18f * s, cy + 0.30f * s },
        { cx + 0.10f * s, cy - 0.05f * s },
        { cx - 0.10f * s, cy - 0.05f * s }
    };
    polyFillOutline(body, 4, fill, outline);
    Rectangle crown = { cx - 0.22f * s, cy - 0.15f * s, 0.44f * s, 0.10f * s };
    DrawRectangleRec(crown, fill);
    DrawRectangleLinesEx(crown, 1.5f, outline);
    for (int i = -2; i <= 2; i++) {
        float px = cx + i * 0.10f * s;
        Vector2 pt[3] = {
            { px - 0.04f * s, cy - 0.15f * s },
            { px,             cy - 0.30f * s },
            { px + 0.04f * s, cy - 0.15f * s }
        };
        polyFillOutline(pt, 3, fill, outline);
        DrawCircleV({ px, cy - 0.31f * s }, 0.030f * s, fill);
        DrawRing({ px, cy - 0.31f * s }, 0.020f * s, 0.030f * s, 0, 360, 16, outline);
    }
}
void drawKing(float cx, float cy, float s, Color fill, Color outline) {
    ellipseFillOutline(cx, cy + 0.32f * s, 0.24f * s, 0.06f * s, fill, outline);
    Vector2 body[4] = {
        { cx - 0.18f * s, cy + 0.30f * s },
        { cx + 0.18f * s, cy + 0.30f * s },
        { cx + 0.10f * s, cy - 0.05f * s },
        { cx - 0.10f * s, cy - 0.05f * s }
    };
    polyFillOutline(body, 4, fill, outline);
    Rectangle crown = { cx - 0.22f * s, cy - 0.15f * s, 0.44f * s, 0.10f * s };
    DrawRectangleRec(crown, fill);
    DrawRectangleLinesEx(crown, 1.5f, outline);
    Rectangle cv = { cx - 0.02f * s, cy - 0.36f * s, 0.04f * s, 0.20f * s };
    Rectangle ch = { cx - 0.09f * s, cy - 0.28f * s, 0.18f * s, 0.04f * s };
    DrawRectangleRec(cv, fill); DrawRectangleRec(ch, fill);
    DrawRectangleLinesEx(cv, 1.2f, outline);
    DrawRectangleLinesEx(ch, 1.2f, outline);
}

void drawPieceAt(int piece, float cx, float cy, float s) {
    int t = pcType(piece);
    int c = pcColor(piece);
    Color fill    = (c == WHITE) ? Color{250, 250, 250, 255} : Color{ 45,  42,  40, 255};
    Color outline = (c == WHITE) ? Color{ 60,  55,  50, 255} : Color{210, 200, 190, 255};
    switch (t) {
        case PAWN:   drawPawn(cx, cy, s, fill, outline);   break;
        case KNIGHT: drawKnight(cx, cy, s, fill, outline); break;
        case BISHOP: drawBishop(cx, cy, s, fill, outline); break;
        case ROOK:   drawRook(cx, cy, s, fill, outline);   break;
        case QUEEN:  drawQueen(cx, cy, s, fill, outline);  break;
        case KING:   drawKing(cx, cy, s, fill, outline);   break;
    }
}


struct UIGame {
    Board board;
    Screen screen = MENU;
    GameMode mode = PVC;
    int difficulty = 2;
    int humanColor = WHITE;
    int selSq = -1;
    Move legal[64];
    int legalN = 0;
    int lastFrom = -1, lastTo = -1;
    bool animating = false;
    float animT = 0;
    Move animMove;
    int  animPiece = 0;
    Vector2 animFromPx{0, 0}, animToPx{0, 0};

    vector<pair<Move, string>> history;
    vector<Undo> undoStack;
    vector<uint64_t> hashHistory;

    double clock[2] = {600, 600};
    double turnStart = 0;
    int timeControlMins = 10;
    int firstMove = WHITE;

    std::thread aiThread;
    std::atomic<bool> aiDone{false};
    Board aiBoard;
    Move aiBest;
    bool aiThinking = false;

    bool promoting = false;
    Move promoMove;
    int scrollOffset = 0;              // 0 = latest (bottom); positive = scrolled up

    // Keyboard scroll state
    float keyRepeatTimer = 0.0f;

    // Scrollbar drag state
    bool  draggingScrollbar   = false;
    float scrollbarGrabOffset = 0.0f;

    string resultTitle, resultDetail;

    void newGame() {
        string fen = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR ";
        fen += (firstMove == WHITE) ? "w" : "b";
        fen += " KQkq - 0 1";
        board.setFen(fen);

        history.clear();
        undoStack.clear();
        hashHistory.clear();
        hashHistory.push_back(board.hash);

        selSq = -1; legalN = 0;
        lastFrom = lastTo = -1;
        clock[0] = clock[1] = timeControlMins * 60;
        turnStart = GetTime();
        animating = false; promoting = false;
        aiThinking = false;
        scrollOffset = 0;
        keyRepeatTimer = 0.0f;
        draggingScrollbar = false;
        scrollbarGrabOffset = 0.0f;
        if (aiThread.joinable()) aiThread.join();
        resultTitle = resultDetail = "";

        if (mode == PVC && board.side != humanColor) startAI();
    }

    void startAI() {
        if (aiThinking) return;
        aiThinking = true;
        aiDone = false;
        aiBoard = board;
        int d = difficulty;
        if (aiThread.joinable()) aiThread.join();
        aiThread = std::thread([this, d]() {
            Search s(aiBoard);
            int maxDepth, ms;
            switch (d) {
                case 1:  maxDepth = 2;  ms = 300;  break;
                case 2:  maxDepth = 4;  ms = 900;  break;
                case 3:  maxDepth = 8;  ms = 2000; break;
                default: maxDepth = 20; ms = 3500; break;
            }
            aiBest = s.findBestMove(maxDepth, ms);
            aiDone = true;
        });
    }

    void checkAI() {
        if (!aiThinking || !aiDone) return;
        if (aiThread.joinable()) aiThread.join();
        aiThinking = false;
        if (!aiBest.none()) applyMove(aiBest, true);
    }

    void applyMove(Move m, bool fromAI) {
        string san = toSAN(m);
        int pc  = board.b[m.from];

        Undo u;
        board.makeMove(m, u);
        undoStack.push_back(u);
        history.push_back({m, san});
        hashHistory.push_back(board.hash);

        animating = true;
        animT = 0;
        animMove = m;
        animPiece = pc;
        animFromPx = SqToPx(m.from);
        animToPx   = SqToPx(m.to);
        lastFrom = m.from;
        lastTo = m.to;

        double el = GetTime() - turnStart;
        clock[fromAI ? (board.side ^ 1) : (board.side ^ 1)] -= el;
        turnStart = GetTime();

        selSq = -1; legalN = 0;
       
        keyRepeatTimer = 0.0f;
        clampScroll();
        checkGameOver();
    }

    void checkGameOver() {
        MoveList ml; board.genLegal(ml);
        if (ml.size() == 0) {
            screen = GAMEOVER;
            if (board.inCheck(board.side)) {
                resultTitle = (board.side == WHITE) ? "Black wins!" : "White wins!";
                resultDetail = "Checkmate";
            } else {
                resultTitle = "Stalemate";
                resultDetail = "Draw";
            }
            return;
        }
        if (board.halfmove >= 100) {
            screen = GAMEOVER;
            resultTitle = "Draw";
            resultDetail = "50-move rule";
            return;
        }

        int repCount = 0;
        for (auto h : hashHistory) if (h == board.hash) repCount++;
        if (repCount >= 3) {
            screen = GAMEOVER;
            resultTitle = "Draw";
            resultDetail = "Threefold Repetition";
            return;
        }

        if (clock[board.side] <= 0) {
            screen = GAMEOVER;
            resultTitle = "Time Over";
            resultDetail = (board.side == WHITE) ? "Black wins on time" : "White wins on time";
        }
    }

    void undo() {
        if (undoStack.empty() || aiThinking) return;
        int count = 1;
        if (mode == PVC) count = 2;
        for (int i = 0; i < count && !undoStack.empty(); i++) {
            if (history.empty()) break;
            auto pr = history.back(); history.pop_back();
            if (!hashHistory.empty()) hashHistory.pop_back();
            Undo u = undoStack.back(); undoStack.pop_back();
            board.unmakeMove(pr.first, u);
        }
        lastFrom = lastTo = -1;
        animating = false;
        promoting = false;
        scrollOffset = 0;
        keyRepeatTimer = 0.0f;
        draggingScrollbar = false;
        scrollbarGrabOffset = 0.0f;
        turnStart = GetTime();
        screen = PLAYING;
    }

    Vector2 SqToPx(int sq) {
        int f = sq & 7, r = sq >> 4;
        if (humanColor == BLACK) { f = 7 - f; r = 7 - r; }
        return { (float)(BX + f * SQ), (float)(BY + (7 - r) * SQ) };
    }
    int PxToSq(int x, int y) {
        int f = (x - BX) / SQ;
        int r = 7 - (y - BY) / SQ;
        if (humanColor == BLACK) { f = 7 - f; r = 7 - r; }
        if (f < 0 || f > 7 || r < 0 || r > 7) return -1;
        return r * 16 + f;
    }

    string toSAN(Move m) {
        if (m.flags & FLAG_CASTLE) return (m.to > m.from) ? "O-O" : "O-O-O";
        int pc = board.b[m.from];
        int t  = pcType(pc);
        int cap = board.b[m.to] || (m.flags & FLAG_EP);
        string s;
        if (t != PAWN) s += ".PNBRQK"[t];
        if (!s.empty() && cap) s += 'x';
        if (t == PAWN && cap) s += char('a' + (m.from & 7));
        s += char('a' + (m.to & 7));
        s += char('1' + (m.to >> 4));
        if (m.promo) { s += '='; s += ".NBRQ"[m.promo]; }
        return s;
    }


    static constexpr int MOVE_LINE_H   = 26;
    static constexpr int MOVE_HEADER_H = 40;
    static constexpr int MOVE_LIST_Y   = 106;   // offset from PY
    static constexpr int MOVE_LIST_H   = 290;   // PH - this

    int moveListRows() const {
        int hh = PH - MOVE_LIST_H;
        return (hh - MOVE_HEADER_H) / MOVE_LINE_H;
    }
    int moveListTotalRows() const {
        return ((int)history.size() + 1) / 2;
    }
    int moveListMaxScroll() const {
        return max(0, moveListTotalRows() - moveListRows());
    }
    void clampScroll() {
        int maxS = moveListMaxScroll();
        if (scrollOffset < 0)     scrollOffset = 0;
        if (scrollOffset > maxS)  scrollOffset = maxS;
    }

    void update();
    void render();
    void renderMenu();
    void renderBoard();
    void renderPieces();
    void renderPanel();
    void renderPromotion();
    void renderGameOver();
    void click(int mx, int my);
};


void UIGame::renderMenu() {
    ClearBackground(C_BG);
    int cx = W / 2;

    DrawTextC("CHESS", cx, 40, 70, C_TEXT);
    DrawTextC("- Raylib Edition -", cx, 110, 24, C_DIM);

    Rectangle rPVP = { (float)(cx - 220), 160, 440, 50 };
    Rectangle rPVC = { (float)(cx - 220), 220, 440, 50 };
    bool hPVP = CheckCollisionPointRec(GetVirtualMouse(), rPVP);
    bool hPVC = CheckCollisionPointRec(GetVirtualMouse(), rPVC);
    DrawRectangleRec(rPVP, (mode == PVP) ? C_ACCENT : (hPVP ? C_PANEL_2 : C_PANEL));
    DrawRectangleRec(rPVC, (mode == PVC) ? C_ACCENT : (hPVC ? C_PANEL_2 : C_PANEL));
    DrawTextC("Player vs Player",   cx, 172, 24, C_TEXT);
    DrawTextC("Player vs Computer", cx, 232, 24, C_TEXT);

    if (mode == PVC) {
        DrawTextC("Difficulty", cx, 290, 20, C_DIM);
        const char* diffNames[] = { "", "Easy", "Medium", "Hard", "Expert" };
        for (int i = 1; i <= 4; i++) {
            Rectangle rr = { (float)(cx - 240 + (i - 1) * 120), 315, 110, 40 };
            bool h = CheckCollisionPointRec(GetVirtualMouse(), rr);
            DrawRectangleRec(rr, (difficulty == i) ? C_ACCENT : (h ? C_PANEL_2 : C_PANEL));
            DrawTextC(diffNames[i], rr.x + rr.width / 2, 325, 20, C_TEXT);
        }
    }

    DrawTextC("Time Control", cx, 375, 20, C_DIM);
    const char* timeNames[] = { "", "10m", "20m", "30m", "60m" };
    int timeVals[] = { 0, 10, 20, 30, 60 };
    for (int i = 1; i <= 4; i++) {
        Rectangle rr = { (float)(cx - 240 + (i - 1) * 120), 400, 110, 40 };
        bool h = CheckCollisionPointRec(GetVirtualMouse(), rr);
        DrawRectangleRec(rr, (timeControlMins == timeVals[i]) ? C_ACCENT : (h ? C_PANEL_2 : C_PANEL));
        DrawTextC(timeNames[i], rr.x + rr.width / 2, 410, 20, C_TEXT);
    }

    DrawTextC("First Move", cx, 460, 20, C_DIM);
    Rectangle rW = { (float)(cx - 150), 485, 130, 40 };
    Rectangle rB = { (float)(cx +  20), 485, 130, 40 };
    bool hW = CheckCollisionPointRec(GetVirtualMouse(), rW);
    bool hB = CheckCollisionPointRec(GetVirtualMouse(), rB);
    DrawRectangleRec(rW, (firstMove == WHITE) ? C_ACCENT : (hW ? C_PANEL_2 : C_PANEL));
    DrawRectangleRec(rB, (firstMove == BLACK) ? C_ACCENT : (hB ? C_PANEL_2 : C_PANEL));
    DrawTextC("White", rW.x + rW.width / 2, 495, 20, C_TEXT);
    DrawTextC("Black", rB.x + rB.width / 2, 495, 20, C_TEXT);

    if (mode == PVC) {
        DrawTextC("Play as", cx, 535, 20, C_DIM);
        Rectangle rPW = { (float)(cx - 150), 560, 130, 40 };
        Rectangle rPB = { (float)(cx +  20), 560, 130, 40 };
        bool hPW = CheckCollisionPointRec(GetVirtualMouse(), rPW);
        bool hPB = CheckCollisionPointRec(GetVirtualMouse(), rPB);
        DrawRectangleRec(rPW, (humanColor == WHITE) ? C_ACCENT : (hPW ? C_PANEL_2 : C_PANEL));
        DrawRectangleRec(rPB, (humanColor == BLACK) ? C_ACCENT : (hPB ? C_PANEL_2 : C_PANEL));
        DrawTextC("White", rPW.x + rPW.width / 2, 570, 20, C_TEXT);
        DrawTextC("Black", rPB.x + rPB.width / 2, 570, 20, C_TEXT);
    }

    Rectangle rStart = { (float)(cx - 150), 630, 300, 50 };
    bool hStart = CheckCollisionPointRec(GetVirtualMouse(), rStart);
    DrawRectangleRec(rStart, hStart ? Color{130, 200, 120, 255} : C_ACCENT);
    DrawTextC("START GAME", cx, 644, 26, C_TEXT);

    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        auto mp = GetVirtualMouse();
        if (CheckCollisionPointRec(mp, rPVP)) mode = PVP;
        else if (CheckCollisionPointRec(mp, rPVC)) mode = PVC;

        if (mode == PVC) {
            for (int i = 1; i <= 4; i++) {
                Rectangle rr = { (float)(cx - 240 + (i - 1) * 120), 315, 110, 40 };
                if (CheckCollisionPointRec(mp, rr)) difficulty = i;
            }
            Rectangle rPW = { (float)(cx - 150), 560, 130, 40 };
            Rectangle rPB = { (float)(cx +  20), 560, 130, 40 };
            if (CheckCollisionPointRec(mp, rPW)) humanColor = WHITE;
            if (CheckCollisionPointRec(mp, rPB)) humanColor = BLACK;
        }

        for (int i = 1; i <= 4; i++) {
            Rectangle rr = { (float)(cx - 240 + (i - 1) * 120), 400, 110, 40 };
            if (CheckCollisionPointRec(mp, rr)) timeControlMins = timeVals[i];
        }

        if (CheckCollisionPointRec(mp, rW)) firstMove = WHITE;
        if (CheckCollisionPointRec(mp, rB)) firstMove = BLACK;

        if (CheckCollisionPointRec(mp, rStart)) { newGame(); screen = PLAYING; }
    }
}

void UIGame::renderBoard() {
    DrawRectangle(BX - 6, BY - 6, BSIZE + 12, BSIZE + 12, {60, 48, 40, 255});
    for (int r = 0; r < 8; r++) {
        for (int f = 0; f < 8; f++) {
            int dr = r, df = f;
            if (humanColor == BLACK) { dr = 7 - r; df = 7 - f; }
            int sq = dr * 16 + df;
            Color c = ((dr + df) % 2 == 0) ? C_DARK : C_LIGHT;
            DrawRectangle(BX + f * SQ, BY + r * SQ, SQ, SQ, c);

            if (sq == lastFrom || sq == lastTo)
                DrawRectangle(BX + f * SQ, BY + r * SQ, SQ, SQ, C_LAST);
            if (sq == selSq)
                DrawRectangle(BX + f * SQ, BY + r * SQ, SQ, SQ, C_SEL);
        }
    }
    if (board.inCheck(board.side)) {
        Vector2 p = SqToPx(board.kingSq[board.side]);
        DrawRectangle((int)p.x, (int)p.y, SQ, SQ, C_CHECK);
    }

    for (int i = 0; i < legalN; i++) {
        int to = legal[i].to;
        Vector2 p = SqToPx(to);
        float cx = p.x + SQ / 2.0f, cy = p.y + SQ / 2.0f;
        if (board.b[to] || (legal[i].flags & FLAG_EP)) {
            DrawRing({ cx, cy }, SQ * 0.38f, SQ * 0.44f, 0, 360, 32, {0, 0, 0, 80});
        } else {
            DrawCircleV({ cx, cy }, SQ * 0.14f, {0, 0, 0, 80});
        }
    }

    if (humanColor == WHITE) {
        for (int i = 0; i < 8; i++) {
            char f = 'a' + i;
            char r = '1' + (7 - i);
            DrawTextS((char[]){f, 0}, BX + i * SQ + SQ - 20, BY + BSIZE - 20, 16, {40, 40, 40, 180});
            DrawTextS((char[]){r, 0}, BX + 5, BY + i * SQ + 5, 16, {40, 40, 40, 180});
        }
    }
}

void UIGame::renderPieces() {
    for (int sq = 0; sq < 128; sq++) {
        if (sq & 0x88) { sq += 7; continue; }
        if (!board.b[sq]) continue;
        if (animating && sq == animMove.from) continue;
        Vector2 p = SqToPx(sq);
        drawPieceAt(board.b[sq], p.x + SQ / 2.0f, p.y + SQ / 2.0f, SQ);
    }
    if (animating) {
        float t = animT;
        t = t < 0.5f ? 2 * t * t : 1 - powf(-2 * t + 2, 2) / 2;
        Vector2 p = { animFromPx.x + (animToPx.x - animFromPx.x) * t,
                      animFromPx.y + (animToPx.y - animFromPx.y) * t };
        drawPieceAt(animPiece, p.x + SQ / 2.0f, p.y + SQ / 2.0f, SQ);
    }
}

void UIGame::renderPanel() {
    DrawRectangle(PX, PY, PW, PH, C_PANEL);

   
    auto card = [&](int color, int y, const char* name) {
        DrawRectangle(PX + 16, y, PW - 32, 80, C_PANEL_2);
        Vector2 sq = { (float)(PX + 40), (float)(y + 40) };
        drawPieceAt(mkPiece(KING, color), sq.x, sq.y, 60);
        DrawTextS(name, PX + 80, y + 12, 22, C_TEXT);
        DrawTextS(color == WHITE ? "White" : "Black", PX + 80, y + 40, 16, C_DIM);
        int rem = (int)max(0.0, clock[color]);
        char buf[16];
        snprintf(buf, sizeof(buf), "%d:%02d", rem / 60, rem % 60);
        Color tc = clock[color] < 60 ? Color{255, 100, 100, 255} : C_TEXT;
        DrawTextS(buf, PX + PW - 130, y + 20, 40, tc);
    };
    int topColor = (humanColor == WHITE) ? BLACK : WHITE;
    int botColor = humanColor;
    card(topColor, PY + 16, (mode == PVC) ? "Computer" : "Player 2");
    card(botColor, PY + PH - 96, (mode == PVC) ? "You" : "Player 1");

    int hy = PY + MOVE_LIST_Y;
    int hh = PH - MOVE_LIST_H;
    DrawRectangle(PX + 16, hy, PW - 32, hh, C_PANEL_2);

    DrawTextS("Moves", PX + 30, hy + 8, 20, C_DIM);

    int n = history.size();
    int totalRows = moveListTotalRows();
    int rows = moveListRows();

    clampScroll();

    int startRow = max(0, totalRows - rows - scrollOffset);

    for (int i = startRow; i * 2 < n && (i - startRow) < rows; i++) {
        int y = hy + MOVE_HEADER_H + (i - startRow) * MOVE_LINE_H;
        string num = to_string(i + 1) + ".";
        DrawTextS(num.c_str(), PX + 30, y, 20, C_DIM);
        if (i * 2 < n) {
            string w = history[i * 2].second;
            DrawTextS(w.c_str(), PX + 90, y, 20, C_TEXT);
        }
        if (i * 2 + 1 < n) {
            string b = history[i * 2 + 1].second;
            DrawTextS(b.c_str(), PX + 220, y, 20, C_TEXT);
        }
    }

    
    int maxS = moveListMaxScroll();
    if (maxS > 0 && rows > 0 && totalRows > 0) {
        int trackX = PX + PW - 16 - SB_W - SB_M;      
        int trackY = hy + MOVE_HEADER_H;               
        int trackH = hh - MOVE_HEADER_H - SB_M;        

       
        DrawRectangleRounded(
            { (float)trackX, (float)trackY, (float)SB_W, (float)trackH },
            0.5f, 6, Color{ 26, 32, 40, 200 });

   
        float thumbH = max((float)SB_MIN_THUMB, (float)trackH * (float)rows / (float)totalRows);
        float thumbRatio = 1.0f - (float)scrollOffset / (float)maxS;   // 0=top, 1=bottom
        float thumbY = trackY + (trackH - thumbH) * thumbRatio;

        Rectangle thumbRect = { (float)trackX, thumbY, (float)SB_W, thumbH };
        Vector2 mp = GetVirtualMouse();
        bool hovered  = CheckCollisionPointRec(mp, thumbRect);
        bool active   = draggingScrollbar || hovered;

        Color thumbCol = draggingScrollbar
            ? Color{ 175, 200, 235, 255 }
            : (hovered ? Color{ 140, 165, 200, 250 }
                       : Color{ 100, 125, 160, 230 });

        DrawRectangleRounded(thumbRect, 0.5f, 6, thumbCol);
    }

    // --- Button row (FIXED) ---
    int by = PY + PH - 70;
    Rectangle bUndo = { (float)(PX +  16), (float)by, 110, 46 };
    Rectangle bFlip = { (float)(PX + 134), (float)by, 110, 46 };
    Rectangle bResi = { (float)(PX + 252), (float)by, 110, 46 };
    Rectangle bNew  = { (float)(PX + 370), (float)by, 110, 46 };
    auto button = [&](Rectangle r, const char* txt, bool enabled = true) {
        bool h = enabled && CheckCollisionPointRec(GetVirtualMouse(), r);
        DrawRectangleRec(r, h ? C_ACCENT : C_PANEL_2);
        DrawTextC(txt, r.x + r.width / 2, r.y + 13, 20, enabled ? C_TEXT : C_DIM);
    };
    button(bUndo, "Undo", !history.empty() && !aiThinking);
    button(bFlip, "Flip");
    button(bResi, "Resign");
    button(bNew,  "New");

    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        auto mp = GetVirtualMouse();
        if (CheckCollisionPointRec(mp, bUndo) && !history.empty() && !aiThinking) undo();
        if (CheckCollisionPointRec(mp, bFlip)) humanColor ^= 1;
        if (CheckCollisionPointRec(mp, bResi)) {
            screen = GAMEOVER;
            int winner = board.side ^ 1;
            resultTitle  = (winner == WHITE) ? "White wins!" : "Black wins!";
            resultDetail = "By resignation";
        }
        if (CheckCollisionPointRec(mp, bNew)) { screen = MENU; }
    }

    if (aiThinking) {
        DrawTextC("Thinking...", PX + PW / 2.0f, PY + PH / 2.0f - 10, 24, C_ACCENT);
    }
}

void UIGame::renderPromotion() {
    DrawRectangle(0, 0, W, H, {0, 0, 0, 160});
    int cx = W / 2, cy = H / 2;
    DrawRectangle(cx - 240, cy - 100, 480, 200, C_PANEL);
    DrawTextC("Promote to:", cx, cy - 80, 24, C_TEXT);
    int pieceTypes[] = { QUEEN, ROOK, BISHOP, KNIGHT };
    for (int i = 0; i < 4; i++) {
        Rectangle rr = { (float)(cx - 200 + i * 100), (float)(cy - 20), 90, 90 };
        bool h = CheckCollisionPointRec(GetVirtualMouse(), rr);
        DrawRectangleRec(rr, h ? C_ACCENT : C_PANEL_2);
        drawPieceAt(mkPiece(pieceTypes[i], board.side), rr.x + 45, rr.y + 45, 80);
        if (h && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            promoMove.promo = pieceTypes[i];
            promoting = false;
            Move m = promoMove;
            applyMove(m, false);
        }
    }
}

void UIGame::renderGameOver() {
    DrawRectangle(0, 0, W, H, {0, 0, 0, 180});
    int cx = W / 2, cy = H / 2;
    DrawRectangle(cx - 300, cy - 140, 600, 280, C_PANEL);
    DrawTextC(resultTitle.c_str(),  cx, cy - 100, 50, C_TEXT);
    DrawTextC(resultDetail.c_str(), cx, cy - 30, 28, C_DIM);
    Rectangle bRematch = { (float)(cx - 220), (float)(cy + 30), 200, 60 };
    Rectangle bMenu    = { (float)(cx +  20), (float)(cy + 30), 200, 60 };
    bool hR = CheckCollisionPointRec(GetVirtualMouse(), bRematch);
    bool hM = CheckCollisionPointRec(GetVirtualMouse(), bMenu);
    DrawRectangleRec(bRematch, hR ? C_ACCENT : C_PANEL_2);
    DrawRectangleRec(bMenu,    hM ? C_ACCENT : C_PANEL_2);
    DrawTextC("Rematch", cx - 120, cy + 47, 26, C_TEXT);
    DrawTextC("Menu",    cx + 120, cy + 47, 26, C_TEXT);
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        auto mp = GetVirtualMouse();
        if (CheckCollisionPointRec(mp, bRematch)) { newGame(); screen = PLAYING; }
        if (CheckCollisionPointRec(mp, bMenu))    { screen = MENU; }
    }
}

void UIGame::click(int mx, int my) {
    if (animating || promoting || aiThinking) return;
    int sq = PxToSq(mx, my);
    if (sq < 0) return;
    if (mode == PVC && board.side != humanColor) return;

    int pc = board.b[sq];
    if (selSq != -1) {
        for (int i = 0; i < legalN; i++) {
            if (legal[i].to == sq) {
                if (legal[i].promo) {
                    promoting = true;
                    promoMove = legal[i];
                    return;
                }
                applyMove(legal[i], false);
                return;
            }
        }
    }
    if (pc && pcColor(pc) == board.side) {
        selSq = sq;
        legalN = 0;
        MoveList all; board.genLegal(all);
        for (int i = 0; i < all.size() && legalN < 64; i++)
            if (all[i].from == sq) legal[legalN++] = all[i];
    } else {
        selSq = -1;
        legalN = 0;
    }
}

void UIGame::update() {
    if (screen == PLAYING && !promoting) {
        double el = GetTime() - turnStart;
        clock[board.side] -= el;
        turnStart = GetTime();
        if (clock[board.side] <= 0) checkGameOver();
    }
    if (animating) {
        animT += GetFrameTime() * 6.0f;
        if (animT >= 1.0f) animating = false;
    }
    if (screen == PLAYING && mode == PVC && board.side != humanColor) {
        if (!aiThinking && !animating && !promoting) startAI();
        checkAI();
    }

  
    if (screen == PLAYING && !promoting) {
        int rows     = moveListRows();
        int totalRows = moveListTotalRows();
        int maxS     = moveListMaxScroll();

       
        if (maxS > 0 && rows > 0 && totalRows > 0) {
            int hy = PY + MOVE_LIST_Y;
            int hh = PH - MOVE_LIST_H;
            int trackX = PX + PW - 16 - SB_W - SB_M;
            int trackY = hy + MOVE_HEADER_H;
            int trackH = hh - MOVE_HEADER_H - SB_M;

            float thumbH     = max((float)SB_MIN_THUMB, (float)trackH * (float)rows / (float)totalRows);
            float thumbRatio = 1.0f - (float)scrollOffset / (float)maxS;
            float thumbY     = trackY + (trackH - thumbH) * thumbRatio;

            Vector2 mp = GetVirtualMouse();
            Rectangle thumbRect = { (float)trackX, thumbY, (float)SB_W, thumbH };

            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                if (CheckCollisionPointRec(mp, thumbRect)) {
                  
                    draggingScrollbar   = true;
                    scrollbarGrabOffset = mp.y - thumbY;
                } else if (mp.x >= trackX && mp.x < trackX + SB_W &&
                           mp.y >= trackY && mp.y < trackY + trackH) {
                    
                    draggingScrollbar   = true;
                    scrollbarGrabOffset = thumbH * 0.5f;
                    float newThumbY = mp.y - scrollbarGrabOffset;
                    newThumbY = fmaxf((float)trackY, fminf(newThumbY, trackY + trackH - thumbH));
                    float ratio = (newThumbY - trackY) / max(1.0f, (float)(trackH - thumbH));
                    scrollOffset = (int)roundf((1.0f - ratio) * (float)maxS);
                    clampScroll();
                }
            }

            if (draggingScrollbar) {
                if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
                    float newThumbY = mp.y - scrollbarGrabOffset;
                    newThumbY = fmaxf((float)trackY, fminf(newThumbY, trackY + trackH - thumbH));
                    float ratio = (newThumbY - trackY) / max(1.0f, (float)(trackH - thumbH));
                    scrollOffset = (int)roundf((1.0f - ratio) * (float)maxS);
                    clampScroll();
                } else {
                    draggingScrollbar = false;
                }
            }
        } else {
            draggingScrollbar = false;
        }

       
        int step = 0;
        bool upPress   = IsKeyPressed(KEY_UP);
        bool downPress = IsKeyPressed(KEY_DOWN);
        bool upHeld    = IsKeyDown(KEY_UP);
        bool downHeld  = IsKeyDown(KEY_DOWN);

        if (!upHeld && !downHeld) keyRepeatTimer = 0.0f;

        if (upPress) {
            step = +1;
            keyRepeatTimer = 0.35f;
        } else if (downPress) {
            step = -1;
            keyRepeatTimer = 0.35f;
        } else if (upHeld || downHeld) {
            keyRepeatTimer -= GetFrameTime();
            if (keyRepeatTimer <= 0.0f) {
                step = upHeld ? +1 : -1;
                keyRepeatTimer = 0.08f;
            }
        }

        if (step != 0) {
            scrollOffset += step;
            clampScroll();
        }

        if (IsKeyPressed(KEY_PAGE_UP))   { scrollOffset += rows;  clampScroll(); }
        if (IsKeyPressed(KEY_PAGE_DOWN)) { scrollOffset -= rows;  clampScroll(); }
        if (IsKeyPressed(KEY_HOME))      { scrollOffset = maxS;   clampScroll(); }
        if (IsKeyPressed(KEY_END))       { scrollOffset = 0;      clampScroll(); }

        
        Vector2 mp = GetVirtualMouse();
        if (mp.x >= PX + 16 && mp.x <= PX + PW - 16 &&
            mp.y >= PY + MOVE_LIST_Y &&
            mp.y <= PY + MOVE_LIST_Y + (PH - MOVE_LIST_H)) {
            float wheel = GetMouseWheelMove();
            if (wheel != 0.0f) {
                scrollOffset += (int)wheel;      
                clampScroll();
            }
        }
    }

    if (screen == PLAYING && !promoting && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        auto mp = GetVirtualMouse();
        if (mp.x >= BX && mp.x < BX + BSIZE && mp.y >= BY && mp.y < BY + BSIZE)
            click((int)mp.x, (int)mp.y);
    }
}

void UIGame::render() {
    if (screen == MENU) { renderMenu(); return; }
    ClearBackground(C_BG);
    renderBoard();
    renderPieces();
    renderPanel();
    if (promoting) renderPromotion();
    if (screen == GAMEOVER) renderGameOver();
}


int main() {
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_WINDOW_HIGHDPI | FLAG_WINDOW_RESIZABLE);
    InitWindow(W, H, "Chess — Raylib Edition");
    SetWindowMinSize(800, 480);          
    SetTargetFPS(60);
    SetExitKey(KEY_NULL);

    initTables();
    initZobrist();
    uiFont = loadFont();

    canvas = LoadRenderTexture(W, H);
    SetTextureFilter(canvas.texture, TEXTURE_FILTER_BILINEAR);

    UIGame game;
    bool shouldClose = false;

    while (!WindowShouldClose() && !shouldClose) {
        updateVirtualTransform();
        game.update();

        
        BeginTextureMode(canvas);
        ClearBackground(C_BG);
        game.render();
        EndTextureMode();

        
        BeginDrawing();
        ClearBackground({ 12, 12, 18, 255 });
        DrawTexturePro(
            canvas.texture,
            { 0.0f, 0.0f, (float)W, -(float)H },          
            { vOffX, vOffY, W * vScale, H * vScale },
            { 0.0f, 0.0f }, 0.0f,
            Color{ 255, 255, 255, 255 });

        drawWindowControls(shouldClose);                  
        EndDrawing();
    }

    if (game.aiThread.joinable()) game.aiThread.join();
    UnloadRenderTexture(canvas);
    CloseWindow();
    return 0;
}