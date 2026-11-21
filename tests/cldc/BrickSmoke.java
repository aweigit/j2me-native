public class BrickSmoke {
    static int count;
    public static void main(String[] args) throws Exception {
        int sum = 0;
        for (int i = 0; i < 10000; i++) sum += i;
        if (sum != 49995000) throw new RuntimeException("integer arithmetic");
        long big = 1234567890123L;
        if (big / 1000L != 1234567890L) throw new RuntimeException("long arithmetic");
        double d = Math.sqrt(144.0) + 0.5;
        if (d != 12.5) throw new RuntimeException("double arithmetic");
        String s = new StringBuffer("phone").append("ME").append(123).toString();
        if (!s.equals("phoneME123")) throw new RuntimeException("strings");
        for (int i = 0; i < 1000; i++) { byte[] b = new byte[1024]; b[0] = 1; }
        System.gc();
        Thread t = new Thread(new Runnable() { public void run() { count = 42; } });
        t.start(); t.join();
        if (count != 42) throw new RuntimeException("threads");
        System.out.println("BRICK_CLDC_SMOKE_OK sum=" + sum + " double=" + d);
    }
}
