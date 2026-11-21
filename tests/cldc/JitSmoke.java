public final class JitSmoke {
    private static int mix(int value, int seed) {
        for (int i = 0; i < 97; i++) {
            value = ((value << 3) ^ (value >>> 4)) + (seed * 31 + i);
        }
        return value;
    }

    private static double accumulate(int seed) {
        double number = 0.25;
        for (int i = 1; i <= 16; i++) {
            number += (seed + i) * 0.125;
        }
        return Math.sqrt(number);
    }

    public static void main(String[] args) {
        long total = 0;
        double floating = 0;
        for (int i = 0; i < 45000; i++) {
            total += mix(i ^ 2492, i);
            floating += accumulate(i & 127);
            if ((i & 1023) == 0) System.gc();
        }
        System.out.println("JIT_SMOKE total=" + total + " floatingBits=" +
                           Double.doubleToLongBits(floating));
    }
}
