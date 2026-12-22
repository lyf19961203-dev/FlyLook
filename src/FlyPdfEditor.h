#pragma once
// FlyPdfEditor.h — FlyLook v1.5.0 Zero-Dependency Lossless PDF Page Reorder & Delete Engine
// Implements ISO 32000-1 §7.5.6 Incremental Updates supporting BOTH classic xref tables AND
// PDF 1.5+ compressed /XRef streams (with PNG predictors) + /ObjStm compressed object streams!
// Never re-encodes or degrades artwork, fonts, ICC profiles, or vector paths.

#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <map>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace FlyPdfEditor {

// ============================================================================
// Minimal RFC 1950 / 1951 Inflate (for PDF /FlateDecode /XRef & /ObjStm)
// ============================================================================

struct BitReader {
    const uint8_t *data;
    size_t len;
    size_t bytePos = 0;
    uint32_t bitBuf = 0;
    int bitCnt = 0;

    uint32_t ReadBits(int n) {
        while (bitCnt < n) {
            if (bytePos >= len) return 0;
            bitBuf |= static_cast<uint32_t>(data[bytePos++]) << bitCnt;
            bitCnt += 8;
        }
        uint32_t v = bitBuf & ((1u << n) - 1u);
        bitBuf >>= n;
        bitCnt -= n;
        return v;
    }
    void AlignByte() {
        int drop = bitCnt & 7;
        bitBuf >>= drop;
        bitCnt -= drop;
    }
};

struct HuffTable {
    static constexpr int kMaxBits = 15;
    int count[kMaxBits + 1] = {};
    int symbol[288] = {};

    bool Build(const int *lengths, int n) {
        memset(count, 0, sizeof(count));
        for (int i = 0; i < n; ++i) {
            if (lengths[i] < 0 || lengths[i] > kMaxBits) return false;
            count[lengths[i]]++;
        }
        int offs[kMaxBits + 1] = {};
        for (int b = 1; b < kMaxBits; ++b) offs[b + 1] = offs[b] + count[b];
        for (int i = 0; i < n; ++i) {
            if (lengths[i] > 0) symbol[offs[lengths[i]]++] = i;
        }
        return true;
    }

    int Decode(BitReader &br) const {
        int code = 0, first = 0, index = 0;
        for (int len = 1; len <= kMaxBits; ++len) {
            code |= static_cast<int>(br.ReadBits(1));
            int c = count[len];
            if (code - c < first) return symbol[index + (code - first)];
            index += c;
            first = (first + c) << 1;
            code <<= 1;
        }
        return -1;
    }
};

static bool InflateRaw(const uint8_t *src, size_t srcLen, std::vector<uint8_t> &out, size_t maxOut = 32u * 1024u * 1024u) {
    out.clear();
    BitReader br{src, srcLen};

    static const int kLenBase[29]  = {3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
    static const int kLenExtra[29] = {0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
    static const int kDistBase[30] = {1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
    static const int kDistExtra[30]= {0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13};
    static const int kClOrder[19]  = {16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};

    bool bfinal = false;
    while (!bfinal) {
        if (br.bytePos >= srcLen && br.bitCnt == 0) return false;
        bfinal = (br.ReadBits(1) != 0);
        uint32_t btype = br.ReadBits(2);
        if (btype == 0) {
            br.AlignByte();
            uint32_t len = br.ReadBits(16);
            uint32_t nlen = br.ReadBits(16);
            if (((len ^ 0xFFFFu) & 0xFFFFu) != nlen) return false;
            if (br.bytePos + len > srcLen || out.size() + len > maxOut) return false;
            out.insert(out.end(), src + br.bytePos, src + br.bytePos + len);
            br.bytePos += len;
        } else if (btype == 1 || btype == 2) {
            HuffTable litLen, distTab;
            if (btype == 1) {
                int ll[288], dl[32];
                for (int i = 0; i <= 143; ++i) ll[i] = 8;
                for (int i = 144; i <= 255; ++i) ll[i] = 9;
                for (int i = 256; i <= 279; ++i) ll[i] = 7;
                for (int i = 280; i <= 287; ++i) ll[i] = 8;
                for (int i = 0; i < 32; ++i) dl[i] = 5;
                litLen.Build(ll, 288);
                distTab.Build(dl, 32);
            } else {
                int hlit  = static_cast<int>(br.ReadBits(5)) + 257;
                int hdist = static_cast<int>(br.ReadBits(5)) + 1;
                int hclen = static_cast<int>(br.ReadBits(4)) + 4;
                if (hlit > 286 || hdist > 30) return false;
                int clLen[19] = {};
                for (int i = 0; i < hclen; ++i) clLen[kClOrder[i]] = static_cast<int>(br.ReadBits(3));
                HuffTable clTab;
                if (!clTab.Build(clLen, 19)) return false;
                int lengths[320] = {};
                int idx = 0, total = hlit + hdist;
                while (idx < total) {
                    int sym = clTab.Decode(br);
                    if (sym < 0) return false;
                    if (sym < 16) {
                        lengths[idx++] = sym;
                    } else if (sym == 16) {
                        if (idx == 0) return false;
                        int rep = static_cast<int>(br.ReadBits(2)) + 3;
                        int prev = lengths[idx - 1];
                        while (rep-- > 0 && idx < total) lengths[idx++] = prev;
                    } else if (sym == 17) {
                        int rep = static_cast<int>(br.ReadBits(3)) + 3;
                        while (rep-- > 0 && idx < total) lengths[idx++] = 0;
                    } else if (sym == 18) {
                        int rep = static_cast<int>(br.ReadBits(7)) + 11;
                        while (rep-- > 0 && idx < total) lengths[idx++] = 0;
                    } else {
                        return false;
                    }
                }
                if (!litLen.Build(lengths, hlit) || !distTab.Build(lengths + hlit, hdist)) return false;
            }
            for (;;) {
                int sym = litLen.Decode(br);
                if (sym < 0) return false;
                if (sym < 256) {
                    if (out.size() >= maxOut) return false;
                    out.push_back(static_cast<uint8_t>(sym));
                } else if (sym == 256) {
                    break;
                } else {
                    int li = sym - 257;
                    if (li < 0 || li >= 29) return false;
                    int length = kLenBase[li] + static_cast<int>(br.ReadBits(kLenExtra[li]));
                    int di = distTab.Decode(br);
                    if (di < 0 || di >= 30) return false;
                    int dist = kDistBase[di] + static_cast<int>(br.ReadBits(kDistExtra[di]));
                    if (dist <= 0 || static_cast<size_t>(dist) > out.size() || out.size() + length > maxOut) return false;
                    for (int k = 0; k < length; ++k) out.push_back(out[out.size() - static_cast<size_t>(dist)]);
                }
            }
        } else {
            return false;
        }
    }
    return true;
}

static bool InflateZlib(const uint8_t *src, size_t srcLen, std::vector<uint8_t> &out) {
    if (srcLen < 6) return false;
    uint8_t cmf = src[0], flg = src[1];
    if ((cmf & 0x0F) == 8 && (((static_cast<uint32_t>(cmf) << 8) | flg) % 31) == 0) {
        size_t off = (flg & 0x20) ? 6 : 2;
        if (off < srcLen) {
            if (InflateRaw(src + off, srcLen - off, out)) return true;
        }
    }
    return InflateRaw(src, srcLen, out);
}

// ============================================================================
// PDF Object & XRef Parser (Supports Classic XRef, PDF 1.5+ /XRef Streams & /ObjStm)
// ============================================================================

struct XRefEntry {
    int type = 0;          // 0=free, 1=uncompressed at offset, 2=compressed inside ObjStm
    uint64_t field2 = 0;   // byte offset (type 1) or ObjStm object number (type 2)
    uint32_t field3 = 0;   // gen num (type 1) or index inside ObjStm (type 2)
};

struct PdfDocumentIndex {
    std::vector<uint8_t> data;
    std::unordered_map<int, XRefEntry> xref;
    std::unordered_map<int, std::unordered_map<int, std::string>> objStmCache;
    int rootObj = -1;
    int sizeVal = 0;
    uint64_t lastStartXref = 0;
    bool usesXRefStream = false;
};

static bool IsPdfWs(char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\f' || c == '\0';
}

static bool IsPdfDelim(char c) {
    return IsPdfWs(c) || c == '(' || c == ')' || c == '<' || c == '>' ||
           c == '[' || c == ']' || c == '{' || c == '}' || c == '/' || c == '%';
}

static void SkipWsAndComments(const char *s, size_t len, size_t &p) {
    while (p < len) {
        if (IsPdfWs(s[p])) { ++p; continue; }
        if (s[p] == '%') {
            while (p < len && s[p] != '\n' && s[p] != '\r') ++p;
            continue;
        }
        break;
    }
}

// Finds balanced << ... >> starting at or after pos, returning full substring including << and >>
static bool ExtractDictAt(const char *s, size_t len, size_t pos, std::string &outDict, size_t &outEnd) {
    size_t p = pos;
    while (p + 1 < len) {
        if (s[p] == '<' && s[p + 1] == '<') break;
        ++p;
    }
    if (p + 1 >= len) return false;
    size_t start = p;
    int depth = 0;
    while (p < len) {
        if (s[p] == '%' ) { while (p < len && s[p] != '\n' && s[p] != '\r') ++p; continue; }
        if (s[p] == '(') {
            int pd = 1; ++p;
            while (p < len && pd > 0) {
                if (s[p] == '\\' && p + 1 < len) { p += 2; continue; }
                if (s[p] == '(') ++pd;
                else if (s[p] == ')') --pd;
                ++p;
            }
            continue;
        }
        if (p + 1 < len && s[p] == '<' && s[p + 1] == '<') { ++depth; p += 2; continue; }
        if (p + 1 < len && s[p] == '>' && s[p + 1] == '>') {
            --depth; p += 2;
            if (depth == 0) {
                outDict.assign(s + start, p - start);
                outEnd = p;
                return true;
            }
            continue;
        }
        ++p;
    }
    return false;
}

// Finds top-level key "/Key" inside a PDF dictionary string "<< ... >>" and returns offset right after the key
static bool FindTopLevelKey(const std::string &dict, const char *key, size_t &valPos) {
    const char *s = dict.data();
    const size_t len = dict.size();
    const size_t klen = strlen(key);
    size_t p = 0;
    int dictDepth = 0, arrDepth = 0;

    while (p < len) {
        if (s[p] == '%') { while (p < len && s[p] != '\n' && s[p] != '\r') ++p; continue; }
        if (s[p] == '(') {
            int pd = 1; ++p;
            while (p < len && pd > 0) {
                if (s[p] == '\\' && p + 1 < len) { p += 2; continue; }
                if (s[p] == '(') ++pd; else if (s[p] == ')') --pd;
                ++p;
            }
            continue;
        }
        if (p + 1 < len && s[p] == '<' && s[p + 1] == '<') { ++dictDepth; p += 2; continue; }
        if (p + 1 < len && s[p] == '>' && s[p + 1] == '>') { --dictDepth; p += 2; continue; }
        if (s[p] == '[') { ++arrDepth; ++p; continue; }
        if (s[p] == ']') { --arrDepth; ++p; continue; }

        if (dictDepth == 1 && arrDepth == 0 && s[p] == '/' && p + klen <= len &&
            memcmp(s + p, key, klen) == 0 && (p + klen == len || IsPdfDelim(s[p + klen]))) {
            valPos = p + klen;
            SkipWsAndComments(s, len, valPos);
            return true;
        }
        ++p;
    }
    return false;
}

static bool ReadDictInt(const std::string &dict, const char *key, int64_t &outVal) {
    size_t p = 0;
    if (!FindTopLevelKey(dict, key, p)) return false;
    char *endPtr = nullptr;
    long long v = strtoll(dict.c_str() + p, &endPtr, 10);
    if (endPtr == dict.c_str() + p) return false;
    outVal = static_cast<int64_t>(v);
    return true;
}

static bool ReadDictRef(const std::string &dict, const char *key, int &outObjId) {
    size_t p = 0;
    if (!FindTopLevelKey(dict, key, p)) return false;
    int obj = 0, gen = 0;
    char rch = 0;
    if (sscanf(dict.c_str() + p, "%d %d %c", &obj, &gen, &rch) == 3 && rch == 'R' && obj > 0) {
        outObjId = obj;
        return true;
    }
    return false;
}

static bool ReadDictIntArray(const std::string &dict, const char *key, std::vector<int64_t> &outArr) {
    outArr.clear();
    size_t p = 0;
    if (!FindTopLevelKey(dict, key, p) || p >= dict.size() || dict[p] != '[') return false;
    ++p;
    while (p < dict.size()) {
        SkipWsAndComments(dict.data(), dict.size(), p);
        if (p >= dict.size() || dict[p] == ']') break;
        char *endPtr = nullptr;
        long long v = strtoll(dict.c_str() + p, &endPtr, 10);
        if (endPtr == dict.c_str() + p) break;
        outArr.push_back(static_cast<int64_t>(v));
        p = static_cast<size_t>(endPtr - dict.c_str());
    }
    return !outArr.empty();
}

static bool ReadDictRefArray(const std::string &dict, const char *key, std::vector<int> &outRefs) {
    outRefs.clear();
    size_t p = 0;
    if (!FindTopLevelKey(dict, key, p) || p >= dict.size() || dict[p] != '[') return false;
    ++p;
    while (p < dict.size()) {
        SkipWsAndComments(dict.data(), dict.size(), p);
        if (p >= dict.size() || dict[p] == ']') break;
        int obj = 0, gen = 0;
        char rch = 0;
        int consumed = 0;
        if (sscanf(dict.c_str() + p, "%d %d %c%n", &obj, &gen, &rch, &consumed) == 3 && rch == 'R' && consumed > 0) {
            outRefs.push_back(obj);
            p += static_cast<size_t>(consumed);
        } else {
            ++p;
        }
    }
    return !outRefs.empty();
}

static bool ReadDictName(const std::string &dict, const char *key, std::string &outName) {
    size_t p = 0;
    if (!FindTopLevelKey(dict, key, p) || p >= dict.size() || dict[p] != '/') return false;
    size_t s = p + 1;
    size_t e = s;
    while (e < dict.size() && !IsPdfDelim(dict[e])) ++e;
    outName.assign(dict.data() + s, e - s);
    return !outName.empty();
}

static bool ApplyPngPredictorDecode(const std::vector<uint8_t> &in, int columns, std::vector<uint8_t> &out) {
    if (columns <= 0) return false;
    size_t rowBytes = static_cast<size_t>(columns);
    size_t stride = rowBytes + 1;
    if (in.size() % stride != 0) return false;
    size_t rows = in.size() / stride;
    out.assign(rows * rowBytes, 0);

    for (size_t r = 0; r < rows; ++r) {
        uint8_t filter = in[r * stride];
        const uint8_t *srcRow = in.data() + r * stride + 1;
        uint8_t *dstRow = out.data() + r * rowBytes;
        const uint8_t *prevRow = (r > 0) ? (out.data() + (r - 1) * rowBytes) : nullptr;
        for (size_t c = 0; c < rowBytes; ++c) {
            uint8_t raw = srcRow[c];
            uint8_t left = (c > 0) ? dstRow[c - 1] : 0;
            uint8_t up   = prevRow ? prevRow[c] : 0;
            uint8_t upL  = (prevRow && c > 0) ? prevRow[c - 1] : 0;
            uint8_t val = raw;
            if (filter == 1) val = static_cast<uint8_t>(raw + left);
            else if (filter == 2) val = static_cast<uint8_t>(raw + up);
            else if (filter == 3) val = static_cast<uint8_t>(raw + ((static_cast<int>(left) + static_cast<int>(up)) >> 1));
            else if (filter == 4) {
                int p = static_cast<int>(left) + static_cast<int>(up) - static_cast<int>(upL);
                int pa = abs(p - static_cast<int>(left));
                int pb = abs(p - static_cast<int>(up));
                int pc = abs(p - static_cast<int>(upL));
                uint8_t pr = (pa <= pb && pa <= pc) ? left : ((pb <= pc) ? up : upL);
                val = static_cast<uint8_t>(raw + pr);
            }
            dstRow[c] = val;
        }
    }
    return true;
}

static bool ExtractObjectStreamBytes(const PdfDocumentIndex &idx, size_t dictEndPos, const std::string &dict, std::vector<uint8_t> &outBytes) {
    outBytes.clear();
    const char *s = reinterpret_cast<const char *>(idx.data.data());
    size_t len = idx.data.size();
    size_t p = dictEndPos;
    SkipWsAndComments(s, len, p);
    if (p + 6 > len || memcmp(s + p, "stream", 6) != 0) return false;
    p += 6;
    if (p < len && s[p] == '\r') ++p;
    if (p < len && s[p] == '\n') ++p;

    int64_t streamLen = -1;
    ReadDictInt(dict, "/Length", streamLen);
    if (streamLen < 0 || p + static_cast<size_t>(streamLen) > len) {
        // Fallback: scan for endstream
        const char *es = nullptr;
        for (size_t q = p; q + 9 <= len; ++q) {
            if (memcmp(s + q, "endstream", 9) == 0) { es = s + q; break; }
        }
        if (!es) return false;
        streamLen = static_cast<int64_t>(es - (s + p));
        while (streamLen > 0 && (s[p + streamLen - 1] == '\n' || s[p + streamLen - 1] == '\r')) --streamLen;
    }
    if (streamLen <= 0) return false;

    const uint8_t *rawPtr = idx.data.data() + p;
    size_t rawLen = static_cast<size_t>(streamLen);

    std::string filterName;
    bool flate = (ReadDictName(dict, "/Filter", filterName) && filterName == "FlateDecode") ||
                 (dict.find("/FlateDecode") != std::string::npos);
    if (flate) {
        if (!InflateZlib(rawPtr, rawLen, outBytes)) return false;
    } else {
        outBytes.assign(rawPtr, rawPtr + rawLen);
    }

    // Handle /DecodeParms << /Predictor 12 /Columns N >>
    size_t dpPos = 0;
    if (FindTopLevelKey(dict, "/DecodeParms", dpPos)) {
        std::string dpDict;
        size_t dpEnd = 0;
        if (ExtractDictAt(dict.data(), dict.size(), dpPos, dpDict, dpEnd)) {
            int64_t pred = 1, cols = 1;
            ReadDictInt(dpDict, "/Predictor", pred);
            ReadDictInt(dpDict, "/Columns", cols);
            if (pred >= 10 && pred <= 15 && cols > 0) {
                std::vector<uint8_t> decoded;
                if (ApplyPngPredictorDecode(outBytes, static_cast<int>(cols), decoded)) {
                    outBytes = std::move(decoded);
                }
            }
        }
    }
    return true;
}

static bool ParseXRefAt(PdfDocumentIndex &idx, uint64_t offset, int depth = 0) {
    if (depth > 24 || offset >= idx.data.size()) return false;
    const char *s = reinterpret_cast<const char *>(idx.data.data());
    const size_t len = idx.data.size();
    size_t p = static_cast<size_t>(offset);
    SkipWsAndComments(s, len, p);

    if (p + 4 <= len && memcmp(s + p, "xref", 4) == 0) {
        p += 4;
        while (p < len) {
            SkipWsAndComments(s, len, p);
            if (p + 7 <= len && memcmp(s + p, "trailer", 7) == 0) {
                p += 7;
                break;
            }
            int firstObj = 0, count = 0, consumed = 0;
            if (sscanf(s + p, "%d %d%n", &firstObj, &count, &consumed) != 2 || consumed <= 0 || count < 0 || count > 2000000) {
                break;
            }
            p += static_cast<size_t>(consumed);
            for (int i = 0; i < count; ++i) {
                SkipWsAndComments(s, len, p);
                unsigned long long offVal = 0;
                unsigned int genVal = 0;
                char flag = 'f';
                int c2 = 0;
                if (sscanf(s + p, "%llu %u %c%n", &offVal, &genVal, &flag, &c2) != 3 || c2 <= 0) break;
                p += static_cast<size_t>(c2);
                int objNum = firstObj + i;
                if (idx.xref.find(objNum) == idx.xref.end()) {
                    idx.xref[objNum] = {(flag == 'n') ? 1 : 0, offVal, genVal};
                }
            }
        }

        std::string trDict;
        size_t trEnd = 0;
        if (!ExtractDictAt(s, len, p, trDict, trEnd)) return false;

        int rObj = -1;
        if (idx.rootObj < 0 && ReadDictRef(trDict, "/Root", rObj)) idx.rootObj = rObj;
        int64_t szVal = 0;
        if (idx.sizeVal <= 0 && ReadDictInt(trDict, "/Size", szVal)) idx.sizeVal = static_cast<int>(szVal);

        int64_t xrefStm = -1;
        if (ReadDictInt(trDict, "/XRefStm", xrefStm) && xrefStm > 0) {
            ParseXRefAt(idx, static_cast<uint64_t>(xrefStm), depth + 1);
        }
        int64_t prevOff = -1;
        if (ReadDictInt(trDict, "/Prev", prevOff) && prevOff > 0) {
            ParseXRefAt(idx, static_cast<uint64_t>(prevOff), depth + 1);
        }
        return true;
    }

    // PDF 1.5+ /Type /XRef stream object
    std::string dict;
    size_t dictEnd = 0;
    if (!ExtractDictAt(s, len, p, dict, dictEnd)) return false;
    std::string typeName;
    if (!ReadDictName(dict, "/Type", typeName) || typeName != "XRef") return false;
    if (depth == 0) idx.usesXRefStream = true;

    int rObj = -1;
    if (idx.rootObj < 0 && ReadDictRef(dict, "/Root", rObj)) idx.rootObj = rObj;
    int64_t szVal = 0;
    if (idx.sizeVal <= 0 && ReadDictInt(dict, "/Size", szVal)) idx.sizeVal = static_cast<int>(szVal);

    std::vector<int64_t> W;
    if (!ReadDictIntArray(dict, "/W", W) || W.size() != 3) return false;
    int w0 = static_cast<int>(W[0]), w1 = static_cast<int>(W[1]), w2 = static_cast<int>(W[2]);
    if (w0 < 0 || w1 < 0 || w2 < 0 || w0 > 8 || w1 > 8 || w2 > 8) return false;
    int recSz = w0 + w1 + w2;
    if (recSz <= 0) return false;

    std::vector<int64_t> indexArr;
    if (!ReadDictIntArray(dict, "/Index", indexArr) || (indexArr.size() % 2) != 0) {
        indexArr = {0, szVal};
    }

    std::vector<uint8_t> streamBytes;
    if (!ExtractObjectStreamBytes(idx, dictEnd, dict, streamBytes)) return false;

    auto readBE = [](const uint8_t *ptr, int nb) -> uint64_t {
        uint64_t v = 0;
        for (int i = 0; i < nb; ++i) v = (v << 8) | ptr[i];
        return v;
    };

    size_t off = 0;
    for (size_t pair = 0; pair + 1 < indexArr.size(); pair += 2) {
        int startId = static_cast<int>(indexArr[pair]);
        int count   = static_cast<int>(indexArr[pair + 1]);
        for (int i = 0; i < count && off + static_cast<size_t>(recSz) <= streamBytes.size(); ++i) {
            const uint8_t *rp = streamBytes.data() + off;
            off += static_cast<size_t>(recSz);
            int f0 = (w0 > 0) ? static_cast<int>(readBE(rp, w0)) : 1;
            uint64_t f1 = (w1 > 0) ? readBE(rp + w0, w1) : 0;
            uint32_t f2 = (w2 > 0) ? static_cast<uint32_t>(readBE(rp + w0 + w1, w2)) : 0;
            int objNum = startId + i;
            if (idx.xref.find(objNum) == idx.xref.end()) {
                idx.xref[objNum] = {f0, f1, f2};
            }
        }
    }

    int64_t prevOff = -1;
    if (ReadDictInt(dict, "/Prev", prevOff) && prevOff > 0) {
        ParseXRefAt(idx, static_cast<uint64_t>(prevOff), depth + 1);
    }
    return true;
}

static bool LoadObjectDict(PdfDocumentIndex &idx, int objId, std::string &outDict) {
    auto it = idx.xref.find(objId);
    if (it == idx.xref.end()) return false;
    const XRefEntry &e = it->second;

    if (e.type == 1) {
        if (e.field2 >= idx.data.size()) return false;
        size_t endPos = 0;
        return ExtractDictAt(reinterpret_cast<const char *>(idx.data.data()), idx.data.size(),
                             static_cast<size_t>(e.field2), outDict, endPos);
    }
    if (e.type == 2) {
        int stmObjId = static_cast<int>(e.field2);
        auto cit = idx.objStmCache.find(stmObjId);
        if (cit == idx.objStmCache.end()) {
            // Decode /ObjStm once and cache all contained objects!
            auto sit = idx.xref.find(stmObjId);
            if (sit == idx.xref.end() || sit->second.type != 1) return false;
            std::string stmDict;
            size_t stmDictEnd = 0;
            if (!ExtractDictAt(reinterpret_cast<const char *>(idx.data.data()), idx.data.size(),
                               static_cast<size_t>(sit->second.field2), stmDict, stmDictEnd)) return false;
            int64_t nObjs = 0, firstOff = 0;
            if (!ReadDictInt(stmDict, "/N", nObjs) || !ReadDictInt(stmDict, "/First", firstOff)) return false;
            std::vector<uint8_t> rawStm;
            if (!ExtractObjectStreamBytes(idx, stmDictEnd, stmDict, rawStm)) return false;
            if (firstOff < 0 || static_cast<size_t>(firstOff) > rawStm.size()) return false;

            std::string hdr(reinterpret_cast<const char *>(rawStm.data()), static_cast<size_t>(firstOff));
            std::vector<std::pair<int, size_t>> entries;
            size_t hp = 0;
            for (int64_t i = 0; i < nObjs; ++i) {
                SkipWsAndComments(hdr.data(), hdr.size(), hp);
                int oid = 0; unsigned long long rel = 0; int cons = 0;
                if (sscanf(hdr.c_str() + hp, "%d %llu%n", &oid, &rel, &cons) != 2 || cons <= 0) break;
                hp += static_cast<size_t>(cons);
                entries.emplace_back(oid, static_cast<size_t>(firstOff) + static_cast<size_t>(rel));
            }
            auto &bucket = idx.objStmCache[stmObjId];
            for (size_t i = 0; i < entries.size(); ++i) {
                size_t st = entries[i].second;
                size_t en = (i + 1 < entries.size()) ? entries[i + 1].second : rawStm.size();
                if (st < en && en <= rawStm.size()) {
                    bucket[entries[i].first].assign(reinterpret_cast<const char *>(rawStm.data() + st), en - st);
                }
            }
            cit = idx.objStmCache.find(stmObjId);
        }
        auto oit = cit->second.find(objId);
        if (oit == cit->second.end()) return false;
        size_t endPos = 0;
        return ExtractDictAt(oit->second.data(), oit->second.size(), 0, outDict, endPos);
    }
    return false;
}

static void CollectLeafPages(PdfDocumentIndex &idx, int nodeObjId, int rootPagesId,
                             std::vector<int> &leafPages, std::unordered_set<int> &needsParentFix,
                             std::unordered_set<int> &visited, int depth = 0) {
    if (depth > 32 || !visited.insert(nodeObjId).second) return;
    std::string dict;
    if (!LoadObjectDict(idx, nodeObjId, dict)) return;

    std::string typeName;
    ReadDictName(dict, "/Type", typeName);
    if (typeName == "Page") {
        leafPages.push_back(nodeObjId);
        int parentId = -1;
        if (ReadDictRef(dict, "/Parent", parentId) && parentId != rootPagesId) {
            needsParentFix.insert(nodeObjId);
        }
        return;
    }

    std::vector<int> kids;
    if (ReadDictRefArray(dict, "/Kids", kids)) {
        for (int k : kids) {
            CollectLeafPages(idx, k, rootPagesId, leafPages, needsParentFix, visited, depth + 1);
        }
    }
}

static std::string ReplaceParentRefInDict(const std::string &dict, int newParentId) {
    size_t valPos = 0;
    if (!FindTopLevelKey(dict, "/Parent", valPos)) return dict;
    int obj = 0, gen = 0; char rch = 0; int cons = 0;
    if (sscanf(dict.c_str() + valPos, "%d %d %c%n", &obj, &gen, &rch, &cons) == 3 && rch == 'R' && cons > 0) {
        char rep[48] = {};
        _snprintf(rep, sizeof(rep) - 1, "%d 0 R", newParentId);
        return dict.substr(0, valPos) + rep + dict.substr(valPos + static_cast<size_t>(cons));
    }
    return dict;
}

static std::string ApplyRotateDeltaInDict(const std::string &dict, int rotDeltaDeg) {
    int delta = ((rotDeltaDeg % 360) + 360) % 360;
    if (delta == 0) return dict;

    size_t valPos = 0;
    if (FindTopLevelKey(dict, "/Rotate", valPos)) {
        long long origRot = 0;
        int cons = 0;
        if (sscanf(dict.c_str() + valPos, "%lld%n", &origRot, &cons) == 1 && cons > 0) {
            int newRot = static_cast<int>((((origRot + delta) % 360) + 360) % 360);
            char rep[32] = {};
            _snprintf(rep, sizeof(rep) - 1, "%d", newRot);
            return dict.substr(0, valPos) + rep + dict.substr(valPos + static_cast<size_t>(cons));
        }
    }
    size_t closePos = dict.rfind(">>");
    if (closePos != std::string::npos) {
        char ins[32] = {};
        _snprintf(ins, sizeof(ins) - 1, " /Rotate %d ", delta);
        return dict.substr(0, closePos) + ins + dict.substr(closePos);
    }
    return dict;
}

// ============================================================================
// Public Entry Point: Lossless Save PDF with Reordered / Rotated / Deleted Pages
// newPageIndices: 0-based indices into original pages (e.g. {2, 0, 1} or {0, 2})
// pageRotDeltas: optional parallel array of CW rotation deltas (0, 90, 180, 270)
// ============================================================================

static bool SaveReorderedPdfLossless(const std::wstring &srcPath,
                                     const std::wstring &dstPath,
                                     const std::vector<int> &newPageIndices,
                                     std::wstring &outErr,
                                     const std::vector<int> *pageRotDeltas = nullptr) {
    outErr.clear();
    if (newPageIndices.empty()) {
        outErr = L"至少需要保留 1 个页面，无法保存空 PDF。";
        return false;
    }

    // 1. Read entire source PDF
    HANDLE hf = CreateFileW(srcPath.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                            nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hf == INVALID_HANDLE_VALUE) { outErr = L"无法读取原始 PDF 文件。"; return false; }
    LARGE_INTEGER fsz = {};
    GetFileSizeEx(hf, &fsz);
    if (fsz.QuadPart < 32 || fsz.QuadPart > 512ll * 1024ll * 1024ll) {
        CloseHandle(hf);
        outErr = L"PDF 文件过大或格式无效。";
        return false;
    }

    PdfDocumentIndex idx;
    idx.data.resize(static_cast<size_t>(fsz.QuadPart));
    size_t got = 0;
    while (got < idx.data.size()) {
        DWORD toRead = static_cast<DWORD>(std::min<size_t>(idx.data.size() - got, 4u << 20));
        DWORD rd = 0;
        if (!ReadFile(hf, idx.data.data() + got, toRead, &rd, nullptr) || rd == 0) break;
        got += rd;
    }
    CloseHandle(hf);
    if (got != idx.data.size() || memcmp(idx.data.data(), "%PDF-", 5) != 0) {
        outErr = L"该文件不是标准 PDF 文档。";
        return false;
    }

    // 2. Locate last startxref
    size_t tailSz = std::min<size_t>(idx.data.size(), 2048u);
    std::string tail(reinterpret_cast<const char *>(idx.data.data() + idx.data.size() - tailSz), tailSz);
    size_t sxPos = tail.rfind("startxref");
    if (sxPos == std::string::npos) { outErr = L"未找到 PDF 交叉引用表（startxref）。"; return false; }
    unsigned long long startXrefOff = 0;
    if (sscanf(tail.c_str() + sxPos + 9, "%llu", &startXrefOff) != 1 || startXrefOff >= idx.data.size()) {
        outErr = L"PDF 交叉引用偏移无效。";
        return false;
    }
    idx.lastStartXref = startXrefOff;

    if (!ParseXRefAt(idx, startXrefOff) || idx.rootObj <= 0) {
        outErr = L"无法解析该 PDF 的对象索引（可能是加密或非标准 PDF）。";
        return false;
    }

    // 3. Resolve Catalog -> /Pages -> ordered leaf /Page object IDs
    std::string rootDict;
    if (!LoadObjectDict(idx, idx.rootObj, rootDict)) { outErr = L"无法读取 PDF 根对象（Catalog）。"; return false; }
    int pagesObjId = -1;
    if (!ReadDictRef(rootDict, "/Pages", pagesObjId) || pagesObjId <= 0) { outErr = L"无法定位 PDF 页面树（/Pages）。"; return false; }

    std::vector<int> leafPages;
    std::unordered_set<int> needsParentFix;
    std::unordered_set<int> visited;
    CollectLeafPages(idx, pagesObjId, pagesObjId, leafPages, needsParentFix, visited);
    if (leafPages.empty()) { outErr = L"未能解析到 PDF 页面节点。"; return false; }

    std::vector<int> targetLeafIds;
    targetLeafIds.reserve(newPageIndices.size());
    for (int pi : newPageIndices) {
        if (pi < 0 || pi >= static_cast<int>(leafPages.size())) {
            outErr = L"页面索引越界。";
            return false;
        }
        targetLeafIds.push_back(leafPages[static_cast<size_t>(pi)]);
    }

    // 4. Build ISO 32000-1 Incremental Update Buffer (100% lossless!)
    std::string patch = "\n";
    std::map<int, uint64_t> updatedOffsets;
    const uint64_t baseOff = static_cast<uint64_t>(idx.data.size());

    // Emit updated root /Pages object with exact new Kids order & Count
    {
        updatedOffsets[pagesObjId] = baseOff + patch.size();
        char hdr[64] = {};
        _snprintf(hdr, sizeof(hdr) - 1, "%d 0 obj\n<< /Type /Pages /Count %zu /Kids [", pagesObjId, targetLeafIds.size());
        patch += hdr;
        for (int lid : targetLeafIds) {
            char refBuf[32] = {};
            _snprintf(refBuf, sizeof(refBuf) - 1, " %d 0 R", lid);
            patch += refBuf;
        }
        patch += " ] >>\nendobj\n";
    }

    // Update kept leaf pages that either need /Parent fixed (nested /Pages) or /Rotate updated
    std::unordered_set<int> emittedLeaf;
    for (size_t i = 0; i < targetLeafIds.size(); ++i) {
        int lid = targetLeafIds[i];
        int rotDelta = (pageRotDeltas && i < pageRotDeltas->size())
                           ? ((((*pageRotDeltas)[i] % 360) + 360) % 360)
                           : 0;
        bool needParent = (needsParentFix.count(lid) > 0);
        if ((needParent || rotDelta != 0) && emittedLeaf.insert(lid).second) {
            std::string leafDict;
            if (LoadObjectDict(idx, lid, leafDict)) {
                std::string fixedDict = needParent ? ReplaceParentRefInDict(leafDict, pagesObjId) : leafDict;
                if (rotDelta != 0) fixedDict = ApplyRotateDeltaInDict(fixedDict, rotDelta);
                updatedOffsets[lid] = baseOff + patch.size();
                char hdr[48] = {};
                _snprintf(hdr, sizeof(hdr) - 1, "%d 0 obj\n", lid);
                patch += hdr;
                patch += fixedDict;
                patch += "\nendobj\n";
            }
        }
    }

    int maxObjId = idx.sizeVal;
    for (const auto &kv : updatedOffsets) maxObjId = std::max(maxObjId, kv.first + 1);
    uint64_t newXrefOff = baseOff + patch.size();

    if (!idx.usesXRefStream) {
        // Classic incremental xref table
        patch += "xref\n";
        for (const auto &kv : updatedOffsets) {
            char line[64] = {};
            _snprintf(line, sizeof(line) - 1, "%d 1\n%010llu 00000 n \n",
                      kv.first, static_cast<unsigned long long>(kv.second));
            patch += line;
        }
        char trBuf[256] = {};
        _snprintf(trBuf, sizeof(trBuf) - 1,
                  "trailer\n<< /Size %d /Root %d 0 R /Prev %llu >>\nstartxref\n%llu\n%%%%EOF\n",
                  maxObjId, idx.rootObj,
                  static_cast<unsigned long long>(idx.lastStartXref),
                  static_cast<unsigned long long>(newXrefOff));
        patch += trBuf;
    } else {
        // PDF 1.5+ uncompressed /Type /XRef stream (100% ISO 32000-1 compliant with /Prev!)
        int xrefObjId = maxObjId;
        updatedOffsets[xrefObjId] = newXrefOff;
        int newSize = xrefObjId + 1;

        std::string indexStr;
        std::vector<uint8_t> xbin;
        for (const auto &kv : updatedOffsets) {
            char ib[32] = {};
            _snprintf(ib, sizeof(ib) - 1, " %d 1", kv.first);
            indexStr += ib;
            // /W [1 4 2] -> type=1 (1B), offset (4B BE), gen=0 (2B BE)
            uint32_t off32 = static_cast<uint32_t>(kv.second);
            xbin.push_back(1);
            xbin.push_back(static_cast<uint8_t>((off32 >> 24) & 0xFF));
            xbin.push_back(static_cast<uint8_t>((off32 >> 16) & 0xFF));
            xbin.push_back(static_cast<uint8_t>((off32 >> 8)  & 0xFF));
            xbin.push_back(static_cast<uint8_t>( off32        & 0xFF));
            xbin.push_back(0);
            xbin.push_back(0);
        }

        char xhdr[512] = {};
        _snprintf(xhdr, sizeof(xhdr) - 1,
                  "%d 0 obj\n<< /Type /XRef /Size %d /Root %d 0 R /Prev %llu /W [1 4 2] /Index [%s ] /Length %zu >>\nstream\n",
                  xrefObjId, newSize, idx.rootObj,
                  static_cast<unsigned long long>(idx.lastStartXref),
                  indexStr.c_str(), xbin.size());
        patch += xhdr;
        patch.append(reinterpret_cast<const char *>(xbin.data()), xbin.size());
        char xend[128] = {};
        _snprintf(xend, sizeof(xend) - 1, "\nendstream\nendobj\nstartxref\n%llu\n%%%%EOF\n",
                  static_cast<unsigned long long>(newXrefOff));
        patch += xend;
    }

    // 5. Write atomically to temp file next to dstPath, then swap!
    std::wstring tmpPath = dstPath + L".flytmp";
    HANDLE ho = CreateFileW(tmpPath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (ho == INVALID_HANDLE_VALUE) {
        outErr = L"无法写入目标 PDF 文件（可能被其他程序占用或路径无写权限）。";
        return false;
    }
    auto writeAll = [&](const void *buf, size_t n) -> bool {
        const auto *p = static_cast<const uint8_t *>(buf);
        size_t sent = 0;
        while (sent < n) {
            DWORD chunk = static_cast<DWORD>(std::min<size_t>(n - sent, 4u << 20));
            DWORD wr = 0;
            if (!WriteFile(ho, p + sent, chunk, &wr, nullptr) || wr != chunk) return false;
            sent += wr;
        }
        return true;
    };

    bool wOk = writeAll(idx.data.data(), idx.data.size()) && writeAll(patch.data(), patch.size());
    CloseHandle(ho);
    if (!wOk) {
        DeleteFileW(tmpPath.c_str());
        outErr = L"写入 PDF 数据时发生磁盘错误。";
        return false;
    }

    if (!MoveFileExW(tmpPath.c_str(), dstPath.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        DeleteFileW(tmpPath.c_str());
        outErr = L"覆盖目标 PDF 失败（文件可能正在被 Adobe Acrobat 或其他软件打开占用，建议点击「另存为」）。";
        return false;
    }
    return true;
}

// ============================================================================
// In-Memory Untagged DeviceCMYK PDF Color-Accuracy Patcher
// Fixes Windows.Data.Pdf washed-out DeviceCMYK rendering (RSWOP.icm mismatch):
//   - If a standard print CMYK ICC profile (JapanColor2001Coated / USWebCoatedSWOP /
//     CoatedFOGRA39) is installed on Windows, rewrites raw `k`/`K` to `/FLCMYK cs ... scn`
//     referencing that real /ICCBased profile in an in-memory incremental update.
//   - Otherwise (clean Win10/11 PC without print ICC profiles), rewrites raw `k`/`K` to
//     calibrated sRGB `rg`/`RG` via 16-primary Neugebauer ink-mixing model.
// Never modifies the file on disk!
// ============================================================================

static bool LoadPreferredPrintCmykIcc(std::vector<uint8_t> &outIcc) {
    static SRWLOCK s_iccLock = SRWLOCK_INIT;
    static bool s_loaded = false;
    static std::vector<uint8_t> s_cachedIcc;

    AcquireSRWLockShared(&s_iccLock);
    if (s_loaded) {
        outIcc = s_cachedIcc;
        ReleaseSRWLockShared(&s_iccLock);
        return !outIcc.empty();
    }
    ReleaseSRWLockShared(&s_iccLock);

    AcquireSRWLockExclusive(&s_iccLock);
    if (!s_loaded) {
        wchar_t sysDir[MAX_PATH] = {};
        GetSystemDirectoryW(sysDir, MAX_PATH);
        std::wstring colorDir = std::wstring(sysDir) + L"\\spool\\drivers\\color\\";
        wchar_t commonProg[MAX_PATH] = {};
        GetEnvironmentVariableW(L"CommonProgramFiles", commonProg, MAX_PATH);
        std::wstring adobeDir = (commonProg[0] != 0)
            ? (std::wstring(commonProg) + L"\\Adobe\\Color\\Profiles\\Recommended\\")
            : L"";

        const std::wstring candidates[] = {
            colorDir + L"JapanColor2001Coated.icc",
            adobeDir + L"JapanColor2001Coated.icc",
            colorDir + L"USWebCoatedSWOP.icc",
            adobeDir + L"USWebCoatedSWOP.icc",
            colorDir + L"CoatedFOGRA39.icc",
            adobeDir + L"CoatedFOGRA39.icc"
        };
        for (const auto &p : candidates) {
            if (p.size() < 12) continue;
            HANDLE hf = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (hf == INVALID_HANDLE_VALUE) continue;
            LARGE_INTEGER sz = {};
            if (GetFileSizeEx(hf, &sz) && sz.QuadPart >= 256 && sz.QuadPart <= 8ll * 1024ll * 1024ll) {
                std::vector<uint8_t> buf(static_cast<size_t>(sz.QuadPart));
                DWORD rd = 0;
                if (ReadFile(hf, buf.data(), static_cast<DWORD>(buf.size()), &rd, nullptr) && rd == buf.size()) {
                    s_cachedIcc.swap(buf);
                    CloseHandle(hf);
                    break;
                }
            }
            CloseHandle(hf);
        }
        s_loaded = true;
    }
    outIcc = s_cachedIcc;
    ReleaseSRWLockExclusive(&s_iccLock);
    return !outIcc.empty();
}

static void NeugebauerCmykToSrgb(double c, double m, double y, double k, double &r, double &g, double &b) {
    c = std::max(0.0, std::min(1.0, c));
    m = std::max(0.0, std::min(1.0, m));
    y = std::max(0.0, std::min(1.0, y));
    k = std::max(0.0, std::min(1.0, k));
    // Japan Color 2001 Coated / ISO 12647-2 16 Neugebauer halftone primaries
    static const double kPrim[16][3] = {
        {1.000, 1.000, 1.000}, // 0000 Paper
        {0.000, 0.627, 0.914}, // 1000 C
        {0.894, 0.000, 0.498}, // 0100 M
        {0.114, 0.125, 0.533}, // 1100 CM
        {1.000, 0.945, 0.000}, // 0010 Y
        {0.000, 0.600, 0.267}, // 1010 CY
        {0.902, 0.000, 0.071}, // 0110 MY
        {0.251, 0.129, 0.059}, // 1110 CMY
        {0.137, 0.094, 0.082}, // 0001 K
        {0.000, 0.157, 0.255}, // 1001 CK
        {0.259, 0.039, 0.118}, // 0101 MK
        {0.055, 0.051, 0.157}, // 1101 CMK
        {0.220, 0.165, 0.035}, // 0011 YK
        {0.024, 0.145, 0.075}, // 1011 CYK
        {0.259, 0.043, 0.035}, // 0111 MYK
        {0.039, 0.024, 0.024}  // 1111 CMYK
    };
    const double wc[2] = {1.0 - c, c};
    const double wm[2] = {1.0 - m, m};
    const double wy[2] = {1.0 - y, y};
    const double wk[2] = {1.0 - k, k};
    r = g = b = 0.0;
    for (int idx = 0; idx < 16; ++idx) {
        double w = wc[idx & 1] * wm[(idx >> 1) & 1] * wy[(idx >> 2) & 1] * wk[(idx >> 3) & 1];
        r += w * kPrim[idx][0];
        g += w * kPrim[idx][1];
        b += w * kPrim[idx][2];
    }
    r = std::max(0.0, std::min(1.0, r));
    g = std::max(0.0, std::min(1.0, g));
    b = std::max(0.0, std::min(1.0, b));
}

static bool IsPdfNumToken(const char *s, size_t n, double &val) {
    if (n == 0 || n > 32) return false;
    bool hasDigit = false, hasDot = false;
    size_t i = 0;
    if (s[0] == '+' || s[0] == '-') i = 1;
    for (; i < n; ++i) {
        char ch = s[i];
        if (ch >= '0' && ch <= '9') hasDigit = true;
        else if (ch == '.' && !hasDot) hasDot = true;
        else return false;
    }
    if (!hasDigit) return false;
    char tmp[40] = {};
    memcpy(tmp, s, n);
    val = atof(tmp);
    return true;
}

static bool RewriteDeviceCmykContentStream(const std::string &in, bool useIccSpace, std::string &out) {
    struct Tok { size_t pos; size_t len; bool isNum; double val; };
    std::vector<Tok> stack;
    stack.reserve(16);

    out.clear();
    out.reserve(in.size() + 256);
    size_t emitCursor = 0;
    bool modified = false;

    const char *s = in.data();
    const size_t n = in.size();
    size_t i = 0;

    auto isDelim = [](char c) -> bool {
        return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\f' || c == '\0' ||
               c == '(' || c == ')' || c == '<' || c == '>' || c == '[' || c == ']' ||
               c == '{' || c == '}' || c == '/' || c == '%';
    };

    while (i < n) {
        char c = s[i];
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\f' || c == '\0') {
            ++i;
            continue;
        }
        if (c == '%') {
            while (i < n && s[i] != '\n' && s[i] != '\r') ++i;
            continue;
        }
        if (c == '(') {
            int depth = 1;
            ++i;
            while (i < n && depth > 0) {
                if (s[i] == '\\' && i + 1 < n) { i += 2; continue; }
                if (s[i] == '(') ++depth;
                else if (s[i] == ')') --depth;
                ++i;
            }
            stack.clear();
            continue;
        }
        if (c == '<') {
            if (i + 1 < n && s[i + 1] == '<') { i += 2; stack.clear(); continue; }
            ++i;
            while (i < n && s[i] != '>') ++i;
            if (i < n) ++i;
            stack.clear();
            continue;
        }
        if (c == '>' && i + 1 < n && s[i + 1] == '>') { i += 2; stack.clear(); continue; }
        if (c == '[' || c == ']' || c == '{' || c == '}') { ++i; stack.clear(); continue; }
        if (c == '/') {
            ++i;
            while (i < n && !isDelim(s[i])) ++i;
            stack.clear();
            continue;
        }

        size_t start = i;
        while (i < n && !isDelim(s[i])) ++i;
        size_t len = i - start;

        // Inline image safety: skip BI ... ID ... EI
        if (len == 2 && s[start] == 'I' && s[start + 1] == 'D') {
            // Abort stream rewrite safely on inline image streams
            return false;
        }

        double numVal = 0.0;
        if (IsPdfNumToken(s + start, len, numVal)) {
            stack.push_back({start, len, true, numVal});
            if (stack.size() > 8) stack.erase(stack.begin());
            continue;
        }

        if (len == 1 && (s[start] == 'k' || s[start] == 'K') && stack.size() >= 4) {
            const Tok &t0 = stack[stack.size() - 4];
            const Tok &t1 = stack[stack.size() - 3];
            const Tok &t2 = stack[stack.size() - 2];
            const Tok &t3 = stack[stack.size() - 1];
            if (t0.isNum && t1.isNum && t2.isNum && t3.isNum && t0.pos >= emitCursor) {
                bool isStroke = (s[start] == 'K');
                out.append(s + emitCursor, t0.pos - emitCursor);
                char rep[128] = {};
                if (useIccSpace) {
                    _snprintf(rep, sizeof(rep) - 1, "%s %.4g %.4g %.4g %.4g %s",
                              isStroke ? "/FLCMYK CS" : "/FLCMYK cs",
                              t0.val, t1.val, t2.val, t3.val,
                              isStroke ? "SCN" : "scn");
                } else {
                    double r = 0, g = 0, b = 0;
                    NeugebauerCmykToSrgb(t0.val, t1.val, t2.val, t3.val, r, g, b);
                    _snprintf(rep, sizeof(rep) - 1, "%.4f %.4f %.4f %s",
                              r, g, b, isStroke ? "RG" : "rg");
                }
                out += rep;
                emitCursor = start + len;
                modified = true;
            }
        }
        stack.clear();
    }

    if (!modified) return false;
    if (emitCursor < n) out.append(s + emitCursor, n - emitCursor);
    return true;
}

static std::string InjectColorSpaceInResDict(const std::string &resDict, int csArrayObjId) {
    char csEntry[64] = {};
    _snprintf(csEntry, sizeof(csEntry) - 1, "/FLCMYK %d 0 R", csArrayObjId);

    size_t csValPos = 0;
    if (FindTopLevelKey(resDict, "/ColorSpace", csValPos)) {
        // Inline /ColorSpace << ... >>
        if (csValPos + 1 < resDict.size() && resDict[csValPos] == '<' && resDict[csValPos + 1] == '<') {
            return resDict.substr(0, csValPos + 2) + csEntry + " " + resDict.substr(csValPos + 2);
        }
        // Indirect /ColorSpace N 0 R — handled by caller if needed; skip inline rewrite
        return "";
    }
    size_t closePos = resDict.rfind(">>");
    if (closePos == std::string::npos) return "";
    return resDict.substr(0, closePos) + " /ColorSpace<<" + csEntry + ">> " + resDict.substr(closePos);
}

static bool TryPatchUntaggedCmykPdfPage(const uint8_t *pdfBytes, size_t pdfLen,
                                        int targetPageIndex,
                                        std::vector<uint8_t> &outPatchedPdf) {
    outPatchedPdf.clear();
    if (!pdfBytes || pdfLen < 64 || pdfLen > 64u * 1024u * 1024u) return false;
    if (memcmp(pdfBytes, "%PDF-", 5) != 0) return false;

    PdfDocumentIndex idx;
    idx.data.assign(pdfBytes, pdfBytes + pdfLen);

    size_t tailSz = std::min<size_t>(pdfLen, 2048u);
    std::string tail(reinterpret_cast<const char *>(pdfBytes + pdfLen - tailSz), tailSz);
    size_t sxPos = tail.rfind("startxref");
    if (sxPos == std::string::npos) return false;
    unsigned long long startXrefOff = 0;
    if (sscanf(tail.c_str() + sxPos + 9, "%llu", &startXrefOff) != 1 || startXrefOff >= pdfLen) return false;
    idx.lastStartXref = startXrefOff;
    if (!ParseXRefAt(idx, startXrefOff) || idx.rootObj <= 0) return false;

    std::string rootDict;
    if (!LoadObjectDict(idx, idx.rootObj, rootDict)) return false;
    int pagesObjId = -1;
    if (!ReadDictRef(rootDict, "/Pages", pagesObjId) || pagesObjId <= 0) return false;

    std::vector<int> leafPages;
    std::unordered_set<int> needsParentFix;
    std::unordered_set<int> visited;
    CollectLeafPages(idx, pagesObjId, pagesObjId, leafPages, needsParentFix, visited);
    if (leafPages.empty()) return false;

    int pageIdx = std::max(0, std::min(targetPageIndex, static_cast<int>(leafPages.size()) - 1));
    int pageObjId = leafPages[static_cast<size_t>(pageIdx)];
    std::string pageDict;
    if (!LoadObjectDict(idx, pageObjId, pageDict)) return false;

    // Collect /Contents indirect object IDs (single ref or array of refs)
    std::vector<int> contentIds;
    int singleContentId = -1;
    if (ReadDictRef(pageDict, "/Contents", singleContentId) && singleContentId > 0) {
        contentIds.push_back(singleContentId);
    } else {
        ReadDictRefArray(pageDict, "/Contents", contentIds);
    }
    if (contentIds.empty() || contentIds.size() > 16) return false;

    std::vector<uint8_t> iccBytes;
    bool useIccSpace = LoadPreferredPrintCmykIcc(iccBytes);

    // Check if we can inject /FLCMYK into /Resources if useIccSpace
    int resRefId = -1;
    std::string resInlineDict;
    size_t resValPos = 0, resDictEnd = 0;
    bool hasInlineRes = false;
    if (useIccSpace) {
        if (ReadDictRef(pageDict, "/Resources", resRefId) && resRefId > 0) {
            if (!LoadObjectDict(idx, resRefId, resInlineDict)) useIccSpace = false;
        } else if (FindTopLevelKey(pageDict, "/Resources", resValPos) &&
                   ExtractDictAt(pageDict.data(), pageDict.size(), resValPos, resInlineDict, resDictEnd)) {
            hasInlineRes = true;
        } else {
            useIccSpace = false;
        }
        if (useIccSpace) {
            // If /ColorSpace inside /Resources is an indirect ref (not inline <<>>), fall back cleanly to Neugebauer RGB
            size_t csPos = 0;
            if (FindTopLevelKey(resInlineDict, "/ColorSpace", csPos) &&
                !(csPos + 1 < resInlineDict.size() && resInlineDict[csPos] == '<' && resInlineDict[csPos + 1] == '<')) {
                useIccSpace = false;
            }
        }
    }

    // Decompress & rewrite any content stream that contains raw DeviceCMYK `k`/`K`
    std::map<int, std::string> rewrittenStreams;
    for (int cid : contentIds) {
        auto it = idx.xref.find(cid);
        if (it == idx.xref.end() || it->second.type != 1 || it->second.field2 >= idx.data.size()) continue;
        std::string stmDict;
        size_t stmDictEnd = 0;
        if (!ExtractDictAt(reinterpret_cast<const char *>(idx.data.data()), idx.data.size(),
                           static_cast<size_t>(it->second.field2), stmDict, stmDictEnd)) continue;
        std::vector<uint8_t> rawBytes;
        if (!ExtractObjectStreamBytes(idx, stmDictEnd, stmDict, rawBytes) || rawBytes.empty()) continue;
        if (rawBytes.size() > 8u * 1024u * 1024u) continue;
        std::string inText(reinterpret_cast<const char *>(rawBytes.data()), rawBytes.size());
        std::string outText;
        if (RewriteDeviceCmykContentStream(inText, useIccSpace, outText)) {
            rewrittenStreams[cid] = std::move(outText);
        }
    }
    if (rewrittenStreams.empty()) return false;

    // Build ISO 32000-1 incremental update in memory!
    int nextObjId = std::max(idx.sizeVal, 1);
    for (const auto &kv : idx.xref) nextObjId = std::max(nextObjId, kv.first + 1);

    std::string patch = "\n";
    std::map<int, uint64_t> updatedOffsets;
    const uint64_t baseOff = static_cast<uint64_t>(idx.data.size());

    if (useIccSpace) {
        int iccStmObj = nextObjId++;
        int iccArrObj = nextObjId++;

        updatedOffsets[iccStmObj] = baseOff + patch.size();
        char ihdr[96] = {};
        _snprintf(ihdr, sizeof(ihdr) - 1, "%d 0 obj\n<</N 4/Length %zu>>\nstream\n", iccStmObj, iccBytes.size());
        patch += ihdr;
        patch.append(reinterpret_cast<const char *>(iccBytes.data()), iccBytes.size());
        patch += "\nendstream\nendobj\n";

        updatedOffsets[iccArrObj] = baseOff + patch.size();
        char ahdr[96] = {};
        _snprintf(ahdr, sizeof(ahdr) - 1, "%d 0 obj\n[/ICCBased %d 0 R]\nendobj\n", iccArrObj, iccStmObj);
        patch += ahdr;

        std::string newRes = InjectColorSpaceInResDict(resInlineDict, iccArrObj);
        if (newRes.empty()) return false;

        if (hasInlineRes) {
            std::string newPageDict = pageDict.substr(0, resValPos) + newRes + pageDict.substr(resDictEnd);
            updatedOffsets[pageObjId] = baseOff + patch.size();
            char phdr[48] = {};
            _snprintf(phdr, sizeof(phdr) - 1, "%d 0 obj\n", pageObjId);
            patch += phdr;
            patch += newPageDict;
            patch += "\nendobj\n";
        } else {
            updatedOffsets[resRefId] = baseOff + patch.size();
            char rhdr[48] = {};
            _snprintf(rhdr, sizeof(rhdr) - 1, "%d 0 obj\n", resRefId);
            patch += rhdr;
            patch += newRes;
            patch += "\nendobj\n";
        }
    }

    for (const auto &kv : rewrittenStreams) {
        updatedOffsets[kv.first] = baseOff + patch.size();
        char chdr[96] = {};
        _snprintf(chdr, sizeof(chdr) - 1, "%d 0 obj\n<</Length %zu>>\nstream\n", kv.first, kv.second.size());
        patch += chdr;
        patch += kv.second;
        patch += "\nendstream\nendobj\n";
    }

    int maxObjId = nextObjId;
    for (const auto &kv : updatedOffsets) maxObjId = std::max(maxObjId, kv.first + 1);
    uint64_t newXrefOff = baseOff + patch.size();

    if (!idx.usesXRefStream) {
        patch += "xref\n";
        for (const auto &kv : updatedOffsets) {
            char line[64] = {};
            _snprintf(line, sizeof(line) - 1, "%d 1\n%010llu 00000 n \n",
                      kv.first, static_cast<unsigned long long>(kv.second));
            patch += line;
        }
        char trBuf[256] = {};
        _snprintf(trBuf, sizeof(trBuf) - 1,
                  "trailer\n<< /Size %d /Root %d 0 R /Prev %llu >>\nstartxref\n%llu\n%%%%EOF\n",
                  maxObjId, idx.rootObj,
                  static_cast<unsigned long long>(idx.lastStartXref),
                  static_cast<unsigned long long>(newXrefOff));
        patch += trBuf;
    } else {
        int xrefObjId = maxObjId;
        updatedOffsets[xrefObjId] = newXrefOff;
        int newSize = xrefObjId + 1;
        std::string indexStr;
        std::vector<uint8_t> xbin;
        for (const auto &kv : updatedOffsets) {
            char ib[32] = {};
            _snprintf(ib, sizeof(ib) - 1, " %d 1", kv.first);
            indexStr += ib;
            uint32_t off32 = static_cast<uint32_t>(kv.second);
            xbin.push_back(1);
            xbin.push_back(static_cast<uint8_t>((off32 >> 24) & 0xFFu));
            xbin.push_back(static_cast<uint8_t>((off32 >> 16) & 0xFFu));
            xbin.push_back(static_cast<uint8_t>((off32 >> 8) & 0xFFu));
            xbin.push_back(static_cast<uint8_t>(off32 & 0xFFu));
            xbin.push_back(0);
            xbin.push_back(0);
        }
        char xhdr[320] = {};
        _snprintf(xhdr, sizeof(xhdr) - 1,
                  "%d 0 obj\n<< /Type /XRef /Size %d /Root %d 0 R /Prev %llu /W [1 4 2] /Index [%s ] /Length %zu >>\nstream\n",
                  xrefObjId, newSize, idx.rootObj,
                  static_cast<unsigned long long>(idx.lastStartXref),
                  indexStr.c_str(), xbin.size());
        patch += xhdr;
        patch.append(reinterpret_cast<const char *>(xbin.data()), xbin.size());
        char xend[128] = {};
        _snprintf(xend, sizeof(xend) - 1, "\nendstream\nendobj\nstartxref\n%llu\n%%%%EOF\n",
                  static_cast<unsigned long long>(newXrefOff));
        patch += xend;
    }

    outPatchedPdf.resize(idx.data.size() + patch.size());
    memcpy(outPatchedPdf.data(), idx.data.data(), idx.data.size());
    memcpy(outPatchedPdf.data() + idx.data.size(), patch.data(), patch.size());
    return true;
}

// Zero-disk-write whole-document (or single-page) untagged DeviceCMYK incremental patch builder.
// Returns ONLY the ISO 32000-1 incremental tail bytes to be virtually concatenated after [0, pdfLen),
// sharing a single /ICCBased object across all patched pages with zero temporary files!
static bool TryBuildUntaggedCmykPdfPatchTail(const uint8_t *pdfBytes, size_t pdfLen,
                                             int targetPageIndex,
                                             std::string &outPatchTail) {
    outPatchTail.clear();
    if (!pdfBytes || pdfLen < 64 || pdfLen > 64u * 1024u * 1024u) return false;
    if (memcmp(pdfBytes, "%PDF-", 5) != 0) return false;

    PdfDocumentIndex idx;
    idx.data.assign(pdfBytes, pdfBytes + pdfLen);

    size_t tailSz = std::min<size_t>(pdfLen, 2048u);
    std::string tail(reinterpret_cast<const char *>(pdfBytes + pdfLen - tailSz), tailSz);
    size_t sxPos = tail.rfind("startxref");
    if (sxPos == std::string::npos) return false;
    unsigned long long startXrefOff = 0;
    if (sscanf(tail.c_str() + sxPos + 9, "%llu", &startXrefOff) != 1 || startXrefOff >= pdfLen) return false;
    idx.lastStartXref = startXrefOff;
    if (!ParseXRefAt(idx, startXrefOff) || idx.rootObj <= 0) return false;

    std::string rootDict;
    if (!LoadObjectDict(idx, idx.rootObj, rootDict)) return false;
    int pagesObjId = -1;
    if (!ReadDictRef(rootDict, "/Pages", pagesObjId) || pagesObjId <= 0) return false;

    std::vector<int> leafPages;
    std::unordered_set<int> needsParentFix;
    std::unordered_set<int> visited;
    CollectLeafPages(idx, pagesObjId, pagesObjId, leafPages, needsParentFix, visited);
    if (leafPages.empty()) return false;

    std::vector<uint8_t> iccBytes;
    bool hasIccProfile = LoadPreferredPrintCmykIcc(iccBytes);

    int startPg = 0;
    int endPg = static_cast<int>(leafPages.size()) - 1;
    if (targetPageIndex >= 0) {
        startPg = endPg = std::max(0, std::min(targetPageIndex, endPg));
    } else if (endPg >= 128) {
        endPg = 127; // Cap whole-doc scan to 128 pages to bound memory & latency
    }

    int nextObjId = std::max(idx.sizeVal, 1);
    for (const auto &kv : idx.xref) nextObjId = std::max(nextObjId, kv.first + 1);

    std::map<int, std::string> rewrittenStreams;
    std::map<int, std::string> updatedResOrPageObjs;
    bool anyUsesIcc = false;
    int iccStmObj = -1, iccArrObj = -1;
    size_t totalRewrittenBytes = 0;
    static constexpr size_t kMaxTotalRewrittenBytes = 24u * 1024u * 1024u;

    for (int pi = startPg; pi <= endPg; ++pi) {
        if (totalRewrittenBytes >= kMaxTotalRewrittenBytes) break;
        int pageObjId = leafPages[static_cast<size_t>(pi)];
        std::string pageDict;
        if (!LoadObjectDict(idx, pageObjId, pageDict)) continue;

        std::vector<int> contentIds;
        int singleContentId = -1;
        if (ReadDictRef(pageDict, "/Contents", singleContentId) && singleContentId > 0) {
            contentIds.push_back(singleContentId);
        } else {
            ReadDictRefArray(pageDict, "/Contents", contentIds);
        }
        if (contentIds.empty() || contentIds.size() > 16) continue;

        bool pageUseIcc = hasIccProfile;
        int resRefId = -1;
        std::string resInlineDict;
        size_t resValPos = 0, resDictEnd = 0;
        bool hasInlineRes = false;
        if (pageUseIcc) {
            if (ReadDictRef(pageDict, "/Resources", resRefId) && resRefId > 0) {
                if (!LoadObjectDict(idx, resRefId, resInlineDict)) pageUseIcc = false;
            } else if (FindTopLevelKey(pageDict, "/Resources", resValPos) &&
                       ExtractDictAt(pageDict.data(), pageDict.size(), resValPos, resInlineDict, resDictEnd)) {
                hasInlineRes = true;
            } else {
                pageUseIcc = false;
            }
            if (pageUseIcc) {
                size_t csPos = 0;
                if (FindTopLevelKey(resInlineDict, "/ColorSpace", csPos) &&
                    !(csPos + 1 < resInlineDict.size() && resInlineDict[csPos] == '<' && resInlineDict[csPos + 1] == '<')) {
                    pageUseIcc = false;
                }
            }
        }

        bool pageHadRewrite = false;
        for (int cid : contentIds) {
            if (rewrittenStreams.count(cid) > 0) { pageHadRewrite = true; continue; }
            auto it = idx.xref.find(cid);
            if (it == idx.xref.end() || it->second.type != 1 || it->second.field2 >= idx.data.size()) continue;
            std::string stmDict;
            size_t stmDictEnd = 0;
            if (!ExtractDictAt(reinterpret_cast<const char *>(idx.data.data()), idx.data.size(),
                               static_cast<size_t>(it->second.field2), stmDict, stmDictEnd)) continue;
            std::vector<uint8_t> rawBytes;
            if (!ExtractObjectStreamBytes(idx, stmDictEnd, stmDict, rawBytes) || rawBytes.empty()) continue;
            if (rawBytes.size() > 8u * 1024u * 1024u) continue;
            std::string inText(reinterpret_cast<const char *>(rawBytes.data()), rawBytes.size());
            std::string outText;
            if (RewriteDeviceCmykContentStream(inText, pageUseIcc, outText)) {
                totalRewrittenBytes += outText.size();
                rewrittenStreams[cid] = std::move(outText);
                pageHadRewrite = true;
            }
        }

        if (pageHadRewrite && pageUseIcc) {
            if (!anyUsesIcc) {
                iccStmObj = nextObjId++;
                iccArrObj = nextObjId++;
                anyUsesIcc = true;
            }
            std::string newRes = InjectColorSpaceInResDict(resInlineDict, iccArrObj);
            if (!newRes.empty()) {
                if (hasInlineRes) {
                    updatedResOrPageObjs[pageObjId] = pageDict.substr(0, resValPos) + newRes + pageDict.substr(resDictEnd);
                } else {
                    updatedResOrPageObjs[resRefId] = std::move(newRes);
                }
            }
        }
    }

    if (rewrittenStreams.empty()) return false;

    std::string patch = "\n";
    std::map<int, uint64_t> updatedOffsets;
    const uint64_t baseOff = static_cast<uint64_t>(idx.data.size());

    if (anyUsesIcc) {
        updatedOffsets[iccStmObj] = baseOff + patch.size();
        char ihdr[96] = {};
        _snprintf(ihdr, sizeof(ihdr) - 1, "%d 0 obj\n<</N 4/Length %zu>>\nstream\n", iccStmObj, iccBytes.size());
        patch += ihdr;
        patch.append(reinterpret_cast<const char *>(iccBytes.data()), iccBytes.size());
        patch += "\nendstream\nendobj\n";

        updatedOffsets[iccArrObj] = baseOff + patch.size();
        char ahdr[96] = {};
        _snprintf(ahdr, sizeof(ahdr) - 1, "%d 0 obj\n[/ICCBased %d 0 R]\nendobj\n", iccArrObj, iccStmObj);
        patch += ahdr;

        for (const auto &kv : updatedResOrPageObjs) {
            updatedOffsets[kv.first] = baseOff + patch.size();
            char ohdr[48] = {};
            _snprintf(ohdr, sizeof(ohdr) - 1, "%d 0 obj\n", kv.first);
            patch += ohdr;
            patch += kv.second;
            patch += "\nendobj\n";
        }
    }

    for (const auto &kv : rewrittenStreams) {
        updatedOffsets[kv.first] = baseOff + patch.size();
        char chdr[96] = {};
        _snprintf(chdr, sizeof(chdr) - 1, "%d 0 obj\n<</Length %zu>>\nstream\n", kv.first, kv.second.size());
        patch += chdr;
        patch += kv.second;
        patch += "\nendstream\nendobj\n";
    }

    int maxObjId = nextObjId;
    for (const auto &kv : updatedOffsets) maxObjId = std::max(maxObjId, kv.first + 1);
    uint64_t newXrefOff = baseOff + patch.size();

    if (!idx.usesXRefStream) {
        patch += "xref\n";
        for (const auto &kv : updatedOffsets) {
            char line[64] = {};
            _snprintf(line, sizeof(line) - 1, "%d 1\n%010llu 00000 n \n",
                      kv.first, static_cast<unsigned long long>(kv.second));
            patch += line;
        }
        char trBuf[256] = {};
        _snprintf(trBuf, sizeof(trBuf) - 1,
                  "trailer\n<< /Size %d /Root %d 0 R /Prev %llu >>\nstartxref\n%llu\n%%%%EOF\n",
                  maxObjId, idx.rootObj,
                  static_cast<unsigned long long>(idx.lastStartXref),
                  static_cast<unsigned long long>(newXrefOff));
        patch += trBuf;
    } else {
        int xrefObjId = maxObjId;
        updatedOffsets[xrefObjId] = newXrefOff;
        int newSize = xrefObjId + 1;
        std::string indexStr;
        std::vector<uint8_t> xbin;
        for (const auto &kv : updatedOffsets) {
            char ib[32] = {};
            _snprintf(ib, sizeof(ib) - 1, " %d 1", kv.first);
            indexStr += ib;
            uint32_t off32 = static_cast<uint32_t>(kv.second);
            xbin.push_back(1);
            xbin.push_back(static_cast<uint8_t>((off32 >> 24) & 0xFFu));
            xbin.push_back(static_cast<uint8_t>((off32 >> 16) & 0xFFu));
            xbin.push_back(static_cast<uint8_t>((off32 >> 8) & 0xFFu));
            xbin.push_back(static_cast<uint8_t>(off32 & 0xFFu));
            xbin.push_back(0);
            xbin.push_back(0);
        }
        char xhdr[320] = {};
        _snprintf(xhdr, sizeof(xhdr) - 1,
                  "%d 0 obj\n<< /Type /XRef /Size %d /Root %d 0 R /Prev %llu /W [1 4 2] /Index [%s ] /Length %zu >>\nstream\n",
                  xrefObjId, newSize, idx.rootObj,
                  static_cast<unsigned long long>(idx.lastStartXref),
                  indexStr.c_str(), xbin.size());
        patch += xhdr;
        patch.append(reinterpret_cast<const char *>(xbin.data()), xbin.size());
        char xend[128] = {};
        _snprintf(xend, sizeof(xend) - 1, "\nendstream\nendobj\nstartxref\n%llu\n%%%%EOF\n",
                  static_cast<unsigned long long>(newXrefOff));
        patch += xend;
    }

    outPatchTail = std::move(patch);
    return true;
}

// ============================================================================
// Lossless Multi-PDF Merge, Interleaved Reorder, Rotate & Delete (via PDFium)
// Uses Chrome/Acrobat-grade FPDF_ImportPagesByIndex + FPDF_SaveAsCopy so fonts,
// ICC profiles, vector paths, and Freeform Gradients stay 100% lossless!
// ============================================================================

struct PdfMergePageSpec {
    std::wstring srcPath;
    int pageIndex = 0;   // 0-based
    int rotateDelta = 0; // 0, 90, 180, 270 CW delta
};

struct FlyPdfiumFileWriter {
    int version;
    int (*WriteBlock)(FlyPdfiumFileWriter *pThis, const void *pData, unsigned long size);
    HANDLE hFile;
    bool writeFailed;
};

static int FlyPdfiumWriteBlockCb(FlyPdfiumFileWriter *pThis, const void *pData, unsigned long size) {
    if (!pThis || pThis->hFile == INVALID_HANDLE_VALUE || pThis->writeFailed) return 0;
    if (size == 0) return 1;
    const uint8_t *ptr = static_cast<const uint8_t *>(pData);
    unsigned long rem = size;
    while (rem > 0) {
        DWORD chunk = (rem > 0x1000000u) ? 0x1000000u : static_cast<DWORD>(rem);
        DWORD written = 0;
        if (!WriteFile(pThis->hFile, ptr, chunk, &written, nullptr) || written == 0) {
            pThis->writeFailed = true;
            return 0;
        }
        ptr += written;
        rem -= written;
    }
    return 1;
}

static bool ReadWholeFileBytes(const std::wstring &path, std::vector<uint8_t> &out) {
    out.clear();
    HANDLE hf = CreateFileW(path.c_str(), GENERIC_READ,
                            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                            nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hf == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER li = {};
    if (!GetFileSizeEx(hf, &li) || li.QuadPart <= 0 || li.QuadPart > 512ll * 1024ll * 1024ll) {
        CloseHandle(hf);
        return false;
    }
    out.resize(static_cast<size_t>(li.QuadPart));
    size_t done = 0;
    while (done < out.size()) {
        DWORD chunk = static_cast<DWORD>(std::min<size_t>(out.size() - done, 16u * 1024u * 1024u));
        DWORD got = 0;
        if (!ReadFile(hf, out.data() + done, chunk, &got, nullptr) || got == 0) {
            CloseHandle(hf);
            out.clear();
            return false;
        }
        done += got;
    }
    CloseHandle(hf);
    return true;
}

static bool SaveMergedPdfLossless(const std::vector<PdfMergePageSpec> &pages,
                                  const std::wstring &dstPath,
                                  const std::wstring &pdfiumHintDir1,
                                  const std::wstring &pdfiumHintDir2,
                                  std::wstring &outErr,
                                  bool preferCleanPdfiumRebuild = false) {
    outErr.clear();
    if (pages.empty()) {
        outErr = L"至少需要保留 1 个页面才能保存 PDF。";
        return false;
    }

    // Fast path: if all pages come from a single source PDF, try zero-DLL incremental update first!
    bool singleSource = true;
    const std::wstring &firstSrc = pages[0].srcPath;
    for (size_t i = 1; i < pages.size(); ++i) {
        if (_wcsicmp(pages[i].srcPath.c_str(), firstSrc.c_str()) != 0) {
            singleSource = false;
            break;
        }
    }
    if (singleSource && !preferCleanPdfiumRebuild) {
        std::vector<int> order, rots;
        order.reserve(pages.size());
        rots.reserve(pages.size());
        for (const auto &p : pages) {
            order.push_back(p.pageIndex);
            rots.push_back(p.rotateDelta);
        }
        std::wstring incErr;
        if (SaveReorderedPdfLossless(firstSrc, dstPath, order, incErr, &rots)) {
            return true;
        }
        // Fall through to PDFium rebuild if incremental update encountered an unusual PDF structure
    }

    // Multi-PDF lossless merge / clean AI->PDF export via Google PDFium (pdfium.dll)
    HMODULE hMod = GetModuleHandleW(L"pdfium.dll");
    if (!hMod && !pdfiumHintDir1.empty()) hMod = LoadLibraryW((pdfiumHintDir1 + L"\\pdfium.dll").c_str());
    if (!hMod && !pdfiumHintDir2.empty()) hMod = LoadLibraryW((pdfiumHintDir2 + L"\\pdfium.dll").c_str());
    if (!hMod) hMod = LoadLibraryW(L"pdfium.dll");
    if (!hMod && singleSource && preferCleanPdfiumRebuild) {
        // Offline fallback when pdfium.dll is not yet downloaded: zero-dependency ISO 32000-1 lossless copy
        std::vector<int> order, rots;
        order.reserve(pages.size());
        rots.reserve(pages.size());
        for (const auto &p : pages) {
            order.push_back(p.pageIndex);
            rots.push_back(p.rotateDelta);
        }
        std::wstring incErr;
        if (SaveReorderedPdfLossless(firstSrc, dstPath, order, incErr, &rots)) {
            return true;
        }
    }
    if (!hMod) {
        outErr = L"合并多个 PDF 需要内置独立矢量引擎（pdfium.dll）。\n请等待数秒待其自动下载完成后重试保存。";
        return false;
    }

    using PFN_Init      = void (*)();
    using PFN_LoadMem   = void *(*)(const void *, int, const char *);
    using PFN_CloseDoc  = void (*)(void *);
    using PFN_CreateNew = void *(*)();
    using PFN_ImportIdx = int (*)(void *, void *, const int *, unsigned long, int);
    using PFN_LoadPage  = void *(*)(void *, int);
    using PFN_ClosePage = void (*)(void *);
    using PFN_GetRot    = int (*)(void *);
    using PFN_SetRot    = void (*)(void *, int);
    using PFN_SaveCopy  = int (*)(void *, FlyPdfiumFileWriter *, unsigned long);

    auto pInit      = reinterpret_cast<PFN_Init>(GetProcAddress(hMod, "FPDF_InitLibrary"));
    auto pLoadMem   = reinterpret_cast<PFN_LoadMem>(GetProcAddress(hMod, "FPDF_LoadMemDocument"));
    auto pCloseDoc  = reinterpret_cast<PFN_CloseDoc>(GetProcAddress(hMod, "FPDF_CloseDocument"));
    auto pCreateNew = reinterpret_cast<PFN_CreateNew>(GetProcAddress(hMod, "FPDF_CreateNewDocument"));
    auto pImportIdx = reinterpret_cast<PFN_ImportIdx>(GetProcAddress(hMod, "FPDF_ImportPagesByIndex"));
    auto pLoadPage  = reinterpret_cast<PFN_LoadPage>(GetProcAddress(hMod, "FPDF_LoadPage"));
    auto pClosePage = reinterpret_cast<PFN_ClosePage>(GetProcAddress(hMod, "FPDF_ClosePage"));
    auto pGetRot    = reinterpret_cast<PFN_GetRot>(GetProcAddress(hMod, "FPDFPage_GetRotation"));
    auto pSetRot    = reinterpret_cast<PFN_SetRot>(GetProcAddress(hMod, "FPDFPage_SetRotation"));
    auto pSaveCopy  = reinterpret_cast<PFN_SaveCopy>(GetProcAddress(hMod, "FPDF_SaveAsCopy"));

    if (!pInit || !pLoadMem || !pCloseDoc || !pCreateNew || !pImportIdx || !pSaveCopy) {
        outErr = L"当前 PDFium 引擎版本缺少合并导出接口。";
        return false;
    }
    pInit();

    struct LoadedSrc {
        std::wstring path;
        std::vector<uint8_t> bytes;
        void *doc = nullptr;
    };
    std::vector<LoadedSrc> sources;
    auto getOrLoadSrc = [&](const std::wstring &srcPath) -> void * {
        for (auto &s : sources) {
            if (_wcsicmp(s.path.c_str(), srcPath.c_str()) == 0) return s.doc;
        }
        LoadedSrc ns;
        ns.path = srcPath;
        if (!ReadWholeFileBytes(srcPath, ns.bytes)) return nullptr;
        ns.doc = pLoadMem(ns.bytes.data(), static_cast<int>(ns.bytes.size()), nullptr);
        if (!ns.doc) return nullptr;
        sources.push_back(std::move(ns));
        return sources.back().doc;
    };

    void *dstDoc = pCreateNew();
    if (!dstDoc) {
        outErr = L"创建目标 PDF 文档失败。";
        return false;
    }

    bool importOk = true;
    int destIdx = 0;
    for (const auto &spec : pages) {
        void *srcDoc = getOrLoadSrc(spec.srcPath);
        if (!srcDoc) {
            outErr = L"无法读取源 PDF 文件（可能已加密或被删除）：" + spec.srcPath;
            importOk = false;
            break;
        }
        int pgIdx = spec.pageIndex;
        if (!pImportIdx(dstDoc, srcDoc, &pgIdx, 1, destIdx)) {
            outErr = L"导入 PDF 页面失败（可能包含受保护或损坏的页面）。";
            importOk = false;
            break;
        }
        int deltaSteps = (((spec.rotateDelta % 360) + 360) % 360) / 90;
        if (deltaSteps != 0 && pLoadPage && pClosePage && pGetRot && pSetRot) {
            void *pg = pLoadPage(dstDoc, destIdx);
            if (pg) {
                int curRot = pGetRot(pg);
                pSetRot(pg, (curRot + deltaSteps) & 3);
                pClosePage(pg);
            }
        }
        ++destIdx;
    }

    bool saveOk = false;
    std::wstring tmpPath = dstPath + L".flytmp";
    if (importOk) {
        HANDLE hOut = CreateFileW(tmpPath.c_str(), GENERIC_WRITE, 0, nullptr,
                                  CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (hOut == INVALID_HANDLE_VALUE) {
            outErr = L"无法写入目标文件，请检查路径权限或是否被其他程序占用。";
        } else {
            FlyPdfiumFileWriter fw = {};
            fw.version = 1;
            fw.WriteBlock = FlyPdfiumWriteBlockCb;
            fw.hFile = hOut;
            fw.writeFailed = false;
            int sv = pSaveCopy(dstDoc, &fw, 2 /* FPDF_NO_INCREMENTAL */);
            FlushFileBuffers(hOut);
            CloseHandle(hOut);
            saveOk = (sv != 0 && !fw.writeFailed);
            if (!saveOk) {
                DeleteFileW(tmpPath.c_str());
                outErr = L"写入合并后的 PDF 文件失败。";
            }
        }
    }

    pCloseDoc(dstDoc);
    for (auto &s : sources) {
        if (s.doc) pCloseDoc(s.doc);
    }

    if (saveOk) {
        if (!MoveFileExW(tmpPath.c_str(), dstPath.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
            DeleteFileW(tmpPath.c_str());
            outErr = L"无法覆盖目标 PDF（可能正被其他程序打开），请尝试「另存为」新文件。";
            return false;
        }
    }
    return saveOk;
}

} // namespace FlyPdfEditor
