package boull;
import java.lang.reflect.Method;
public final class PartyTextureCleanup implements Runnable {
 private final Object manager, key;
 private final Method delete;
 public PartyTextureCleanup(Object manager, Object key, Method delete) {
  this.manager=manager;this.key=key;this.delete=delete;
 }
 public void run() {
  try { delete.invoke(manager,key); }
  catch (ReflectiveOperationException | RuntimeException ignored) { }
 }
}
