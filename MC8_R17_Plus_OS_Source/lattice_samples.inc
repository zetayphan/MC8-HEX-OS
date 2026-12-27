/* Original scripts from Hex Terminal Pro X experiments. */
static const struct {const char *name,*text;} examples[]={
    {"demo.hex","# Hex Terminal Pro X V2 example\nengine status\ncompute 0xA3 + 0x7F\nrgb analyze\nhex 8\n"},
    {"demo_v6.hex","# Run after stop\nlet mask = 0xFF\ncheckpoint save before_demo\nrepeat 3 {\n transform xor mask 0 16\n transform add 0x10 0 16\n}\ncheckpoint save after_demo\n"},
    {"v3_demo.hex","# Hex Terminal Pro X V3 sample language\nLET seed = 0xA3\nLET mask = 0xFF\nLET result = (seed << 1) & mask\nPRINT result\nASSERT result == 0x46\nREPEAT 3\n  LET result = (result + 0x10) & mask\n  PRINT result\nEND\nNATIVE status\nNATIVE hex 8\nNATIVE rgb analyze\n"},
    {"v4_native.hex","# V4 actual native engine read/write example\nNATIVE status\nREAD before = 0\nPRINT before\nTRANSFORM 0 (VALUE ^ 0x00FF00) & 0xFFFFFF\nREAD after = 0\nPRINT after\nASSERT after == (before ^ 0x00FF00)\nNATIVE hex 4\n"},
    {"v8_channels.hex","# Unpack a 24-bit RGB cell. This script only reads the lattice.\nFUNCTION red(x)\n  RETURN (x >> 16) & 255\nEND\nREAD value = 0\nLET rgb = [red(value), (value >> 8) & 255, value & 255]\nPRINT rgb\nIF rgb[0] > 127\n  PRINT 1\nELSE\n  PRINT 0\nEND\nASSERT len(rgb) == 3\n"},
};
