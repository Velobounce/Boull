package net.minecraft.client.renderer.texture;
import net.minecraft.util.ResourceLocation;
public class TextureManager {public static int deleted;public ResourceLocation getDynamicTextureLocation(String name,DynamicTexture texture){return new ResourceLocation(name);}public void deleteTexture(ResourceLocation key){++deleted;}}

