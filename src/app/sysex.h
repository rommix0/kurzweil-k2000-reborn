#pragma once
// The K2000's own SysEx messages for its objects (Musician's Guide, chapter 30). Data goes as two bytes of 4 bits each.
#include <cstdint>
#include <string>
#include <vector>

namespace k2::app::sysex {

using Bytes = std::vector<uint8_t>;
enum Type : uint8_t { Dump = 0, Load = 1, Dack = 2, Dnak = 3, Dir = 4, Info = 5, Del = 7, Write = 9, DirBank = 12, EndOfBank = 13 };
enum Refused { Edited = 1, Checksum = 2, Range = 3, NotFound = 4, Full = 5 };  // the code in a DNAK
constexpr int kProgram = 132, kKeymap = 133, kEffect = 113;
constexpr int kMostName = 16;

inline void put(Bytes& to, int v, int bytes) {
    while (bytes-- > 0) to.push_back(uint8_t(v >> 7 * bytes & 127));
}
inline int number(const uint8_t* d, int bytes) {
    int v = 0;
    while (bytes-- > 0) v = v << 7 | *d++;
    return v;
}
inline Bytes message(Type type, int object, int id) {
    Bytes m{0xF0, 0x07, 0x00, 0x78, uint8_t(type)};
    put(m, object, 2);
    put(m, id, 2);
    return m;
}
inline void putData(Bytes& m, const uint8_t* data, int size) {
    int sum = 0;
    for (int i = 0; i < size; ++i)
        for (const int half : {data[i] >> 4, data[i] & 15}) {
            m.push_back(uint8_t(half));
            sum += half;
        }
    m.push_back(uint8_t(sum & 127));
}
inline Bytes ask(Type type, int object, int id) {  // Dir, Del
    Bytes m = message(type, object, id);
    m.push_back(0xF7);
    return m;
}
inline Bytes dump(int object, int id, int offset, int size) {
    Bytes m = message(Dump, object, id);
    put(m, offset, 3);
    put(m, size, 3);
    m.push_back(0);
    m.push_back(0xF7);
    return m;
}
inline Bytes load(int object, int id, int offset, const uint8_t* data, int size) {  // changes a part of an object
    Bytes m = message(Load, object, id);
    put(m, offset, 3);
    put(m, size, 3);
    m.push_back(0);
    putData(m, data, size);
    m.push_back(0xF7);
    return m;
}
inline Bytes write(int object, int id, const std::string& name, const Bytes& data) {  // a whole one, new or in place of another
    Bytes m = message(Write, object, id);
    put(m, int(data.size()), 3);
    m.push_back(0);
    for (size_t i = 0; i < name.size() && i < size_t(kMostName); ++i) m.push_back(name[i] >= 32 && name[i] < 127 ? uint8_t(name[i]) : uint8_t('_'));
    m.push_back(0);
    m.push_back(0);
    putData(m, data.data(), int(data.size()));
    m.push_back(0xF7);
    return m;
}

struct Answer {
    Type type = Info;
    int object = 0, id = 0, offset = 0, size = 0, code = 0;
    bool inRam = false;
    std::string name;
    Bytes data;
};
inline bool parse(const uint8_t* d, int n, Answer& a) {  // what the K2000 sends; false: something else, or damaged
    if (n < 9 || d[0] != 0xF0 || d[1] != 0x07 || d[3] != 0x78 || d[n - 1] != 0xF7) return false;
    a = {};
    a.type = Type(d[4]);
    a.object = number(d + 5, 2);
    if (a.type == EndOfBank) return true;
    a.id = number(d + 7, 2);
    if ((a.type == Dack || a.type == Dnak) && n >= 16) {
        a.offset = number(d + 9, 3);
        a.size = number(d + 12, 3);
        a.code = a.type == Dnak && n >= 17 ? d[15] : 0;
        return true;
    }
    if (a.type == Info && n >= 15) {
        a.size = number(d + 9, 3);
        a.inRam = d[12] == 1;
        for (int i = 13; i < n - 1 && d[i]; ++i) a.name += char(d[i]);
        while (!a.name.empty() && a.name.back() == ' ') a.name.pop_back();
        return true;
    }
    if (a.type != Load || n < 18) return false;
    a.offset = number(d + 9, 3);
    a.size = number(d + 12, 3);
    int sum = 0;
    for (int i = 16; i + 1 < n - 2; i += 2) {
        a.data.push_back(uint8_t(d[i] << 4 | d[i + 1]));
        sum += d[i] + d[i + 1];
    }
    return d[15] == 0 && (sum & 127) == d[n - 2] && int(a.data.size()) == a.size;
}

}  // namespace k2::app::sysex
