import jitperf.JitPerf;
import java.lang.reflect.Field;

/** Match nano_j2me's test_jit_perf timing region. Run in a fresh JVM so
 * the byte and matrix kernels start with the same initial contents. */
public final class JvmComparison {
    private static void result(String name, long begin, int sum) {
        long elapsed = System.nanoTime() - begin;
        System.out.printf(java.util.Locale.ROOT, "RESULT kernel=%s checksum=%08x wall_ms=%.6f%n",
                          name, sum, elapsed / 1e6);
    }

    private static volatile int sink;

    private static Field state(String name) throws ReflectiveOperationException {
        Field f = JitPerf.class.getDeclaredField(name);
        f.setAccessible(true);
        return f;
    }

    // Save and restore the fixture's mutable data outside all timed regions.
    // Keep the measured methods and the JAR identical on both VMs.
    private static void warmup() throws ReflectiveOperationException {
        byte[] tiles = (byte[]) state("tiles").get(null);
        int[][] grid = (int[][]) state("grid").get(null);
        Field total = state("tileSum");
        int original = total.getInt(null);
        byte[] initialTiles = tiles.clone();
        int[][] initialGrid = new int[grid.length][];
        for (int i = 0; i < grid.length; i++) initialGrid[i] = grid[i].clone();
        for (int i = 0; i < 20; i++) {
            int n = 100000 + i;
            sink ^= JitPerf.locals(n) ^ JitPerf.constants(n) ^ JitPerf.fields(n)
                    ^ JitPerf.arrays(n) ^ JitPerf.mixed(n) ^ JitPerf.branches(n)
                    ^ JitPerf.bytes(n) ^ JitPerf.matrix(n);
        }
        total.setInt(null, original);
        System.arraycopy(initialTiles, 0, tiles, 0, tiles.length);
        for (int i = 0; i < grid.length; i++)
            System.arraycopy(initialGrid[i], 0, grid[i], 0, grid[i].length);
    }

    public static void main(String[] args) throws ReflectiveOperationException {
        int n = Integer.parseInt(args[0]);
        JitPerf.warm(0);
        if (args.length > 1) warmup();
        result("locals", System.nanoTime(), JitPerf.locals(n));
        result("constants", System.nanoTime(), JitPerf.constants(n));
        result("fields", System.nanoTime(), JitPerf.fields(n));
        result("arrays", System.nanoTime(), JitPerf.arrays(n));
        result("mixed", System.nanoTime(), JitPerf.mixed(n));
        result("branches", System.nanoTime(), JitPerf.branches(n));
        result("bytes", System.nanoTime(), JitPerf.bytes(n));
        result("matrix", System.nanoTime(), JitPerf.matrix(n));
    }
}
