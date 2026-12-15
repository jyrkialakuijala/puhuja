// Minimal raw-deflate decoder (RFC 1951) for the readers' compressed tables, after puff.c.
#ifndef PUHUJA_INFLATE_H_
#define PUHUJA_INFLATE_H_

#include <cstddef>
#include <cstdint>
#include <string>

namespace puhuja {

class Inflater {
 public:
  Inflater(const unsigned char* in, size_t size) : in_(in), size_(size) {}

  std::string run(size_t expected) {
    out_.reserve(expected);
    int last;
    do {
      last = bits(1);
      const int type = bits(2);
      if (type == 0) {
        stored();
      } else if (type == 1) {
        fixed();
      } else if (type == 2) {
        dynamic();
      } else {
        break;
      }
    } while (!last && pos_ <= size_);
    return out_;
  }

 private:
  struct Huffman {
    uint16_t count[16];
    uint16_t symbol[320];
  };

  int bits(int n) {
    int v = 0;
    for (int i = 0; i < n; ++i) {
      if (bitCount_ == 0) {
        bitBuf_ = pos_ < size_ ? in_[pos_] : 0;
        ++pos_;
        bitCount_ = 8;
      }
      v |= (bitBuf_ & 1) << i;
      bitBuf_ >>= 1;
      --bitCount_;
    }
    return v;
  }

  static void build(Huffman& h, const uint8_t* lengths, int n) {
    uint16_t offs[16];
    for (int i = 0; i < 16; ++i) h.count[i] = 0;
    for (int i = 0; i < n; ++i) ++h.count[lengths[i]];
    h.count[0] = 0;
    offs[1] = 0;
    for (int i = 1; i < 15; ++i) offs[i + 1] = offs[i] + h.count[i];
    for (int i = 0; i < n; ++i)
      if (lengths[i]) h.symbol[offs[lengths[i]]++] = static_cast<uint16_t>(i);
  }

  int decode(const Huffman& h) {
    int code = 0, first = 0, index = 0;
    for (int len = 1; len < 16; ++len) {
      code |= bits(1);
      const int count = h.count[len];
      if (code - count < first) return h.symbol[index + (code - first)];
      index += count;
      first = (first + count) << 1;
      code <<= 1;
    }
    return -1;
  }

  void stored() {
    bitCount_ = 0;  // skip to a byte boundary
    if (pos_ + 4 > size_) return;
    const size_t len = in_[pos_] | (in_[pos_ + 1] << 8);
    pos_ += 4;
    for (size_t i = 0; i < len && pos_ < size_; ++i) out_ += static_cast<char>(in_[pos_++]);
  }

  void codes(const Huffman& lit, const Huffman& dist) {
    static const uint16_t kLenBase[] = {3,  4,  5,  6,  7,  8,  9,  10, 11,  13,  15,  17,  19,  23, 27,
                                        31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
    static const uint8_t kLenExtra[] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2,
                                        2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
    static const uint16_t kDistBase[] = {1,    2,    3,    4,    5,    7,     9,     13,    17,  25,
                                         33,   49,   65,   97,   129,  193,   257,   385,   513, 769,
                                         1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
    static const uint8_t kDistExtra[] = {0, 0, 0, 0, 1, 1, 2, 2,  3,  3,  4,  4,  5,  5,  6,
                                         6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
    for (;;) {
      int sym = decode(lit);
      if (sym < 0 || sym == 256 || pos_ > size_) return;
      if (sym < 256) {
        out_ += static_cast<char>(sym);
        continue;
      }
      sym -= 257;
      if (sym >= 29) return;
      const size_t len = kLenBase[sym] + bits(kLenExtra[sym]);
      const int d = decode(dist);
      if (d < 0 || d >= 30) return;
      const size_t back = kDistBase[d] + bits(kDistExtra[d]);
      if (back > out_.size()) return;
      for (size_t i = 0; i < len; ++i) out_ += out_[out_.size() - back];
    }
  }

  void fixed() {
    uint8_t lengths[320];
    int i = 0;
    for (; i < 144; ++i) lengths[i] = 8;
    for (; i < 256; ++i) lengths[i] = 9;
    for (; i < 280; ++i) lengths[i] = 7;
    for (; i < 288; ++i) lengths[i] = 8;
    Huffman lit, dist;
    build(lit, lengths, 288);
    for (i = 0; i < 30; ++i) lengths[i] = 5;
    build(dist, lengths, 30);
    codes(lit, dist);
  }

  void dynamic() {
    static const uint8_t kOrder[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
    const int nlen = bits(5) + 257, ndist = bits(5) + 1, ncode = bits(4) + 4;
    uint8_t lengths[320] = {};
    for (int i = 0; i < ncode; ++i) lengths[kOrder[i]] = static_cast<uint8_t>(bits(3));
    Huffman lencode, lit, dist;
    build(lencode, lengths, 19);
    int i = 0;
    while (i < nlen + ndist) {
      int sym = decode(lencode);
      if (sym < 0) return;
      if (sym < 16) {
        lengths[i++] = static_cast<uint8_t>(sym);
        continue;
      }
      uint8_t len = 0;
      int rep;
      if (sym == 16) {
        if (i == 0) return;
        len = lengths[i - 1];
        rep = 3 + bits(2);
      } else if (sym == 17) {
        rep = 3 + bits(3);
      } else {
        rep = 11 + bits(7);
      }
      while (rep-- && i < nlen + ndist) lengths[i++] = len;
    }
    build(lit, lengths, nlen);
    build(dist, lengths + nlen, ndist);
    codes(lit, dist);
  }

  const unsigned char* in_;
  size_t size_;
  size_t pos_ = 0;
  int bitBuf_ = 0, bitCount_ = 0;
  std::string out_;
};

}  // namespace puhuja

#endif  // PUHUJA_INFLATE_H_
