package net.minecraft.client.gui;
import net.minecraft.util.ResourceLocation;
public class FontRenderer {
 public byte[] glyphWidth=new byte[65536];
 public static ResourceLocation[] unicodePageLocations=new ResourceLocation[256];
 public static String lastDrawn;
 public int getStringWidth(String text){int width=0;for(int i=0;i<text.length();++i){char c=text.charAt(i);if(c==0x00a7&&i+1<text.length()){++i;continue;}width+=c==' '?4:c>=256?(glyphWidth[c]!=0?9:0):6;}return width;}
 public int drawString(String text,float x,float y,int color,boolean shadow){lastDrawn=text;return getStringWidth(text);}
}

