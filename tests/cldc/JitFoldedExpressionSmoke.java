public final class JitFoldedExpressionSmoke {
    static int[] offsets = new int[128];
    static byte[] bytes = new byte[2048];

    static int sample(int glyph, int index) {
        int a = (bytes[offsets[glyph] + index * 2 + 1] & 255) >> 4;
        int b = bytes[offsets[glyph] + index * 2 + 1] & 15;
        int c = bytes[offsets[glyph] + index * 2 + 2] >> 1;
        int d = bytes[offsets[glyph] + index * 2 + 2] & 1;
        return a + b + c + d;
    }

    public static void main(String[] args) {
        for (int i = 0; i < offsets.length; i++) {
            offsets[i] = i * 8;
        }
        for (int i = 0; i < bytes.length; i++) {
            bytes[i] = (byte)(i % 103);
        }
        long total = 0;
        for (int i = 0; i < 600000; i++) {
            total += sample(i & 127, i % 3);
        }
        if (total != 21384405L) {
            throw new RuntimeException("Folded expression checksum " + total);
        }
        System.out.println("JIT_FOLDED_EXPRESSION_OK total=" + total);
    }
}
