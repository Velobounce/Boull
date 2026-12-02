package net.minecraft.client.renderer.texture;
public class DynamicTexture {private final int[] data;public static int uploads;public DynamicTexture(int w,int h){data=new int[w*h];}public int[] getTextureData(){return data;}public void updateDynamicTexture(){++uploads;}}

