package boull;
public final class PartyTextBridge {
 private PartyTextBridge() {}
 public static String decorate(Object font,String text) {
  try { return nativeDecorate(font,text); }
  catch (UnsatisfiedLinkError stopped) { return text; }
 }
 private static native String nativeDecorate(Object font,String text);
}
