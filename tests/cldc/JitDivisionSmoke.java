public final class JitDivisionSmoke {
    private static int quotient(int a, int b) { return a / b; }
    private static int remainder(int a, int b) { return a % b; }

    private static int workload(int count) {
        int value = 73;
        int sum = 0;
        for (int i = 0; i < count; i++) {
            value = value * 1664525 + 1013904223;
            int divisor = (i & 1023) - 512;
            if (divisor == 0) divisor = 1;
            sum += quotient(value, divisor) ^ remainder(value, divisor);
        }
        return sum;
    }

    public static void main(String[] args) {
        workload(2000000);
        int[] values = {Integer.MIN_VALUE, Integer.MAX_VALUE, -19, -1, 0, 1, 7, 19};
        for (int i = 0; i < values.length; i++) {
            for (int j = 0; j < values.length; j++) {
                int a = values[i], b = values[j];
                if (b == 0) continue;
                if (quotient(a, b) != (int)((long)a / b) ||
                    remainder(a, b) != (int)((long)a % b)) {
                    throw new RuntimeException("incorrect signed division");
                }
            }
        }
        int zero = values[4];
        try {
            quotient(19, zero);
            throw new RuntimeException("division by zero did not throw");
        } catch (ArithmeticException expected) {}
        try {
            remainder(19, zero);
            throw new RuntimeException("remainder by zero did not throw");
        } catch (ArithmeticException expected) {}

        int count = args.length == 0 ? 2000000 : Integer.parseInt(args[0]);
        long started = System.currentTimeMillis();
        int checksum = workload(count);
        long elapsed = System.currentTimeMillis() - started;
        if (count == 2000000 && checksum != 164637953) {
            throw new RuntimeException("wrong checksum: " + checksum);
        }
        System.out.println("JIT_DIVISION_OK iterations=" + count +
                           " checksum=" + checksum + " ms=" + elapsed);
    }
}
