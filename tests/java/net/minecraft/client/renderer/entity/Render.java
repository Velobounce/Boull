package net.minecraft.client.renderer.entity;
import net.minecraft.client.gui.FontRenderer;
import net.minecraft.entity.Entity;
public class Render {private FontRenderer font;public Render(FontRenderer f){font=f;}protected void renderLivingLabel(Entity e,String s,double x,double y,double z,int range){font.drawString(s,0,0,-1,false);}public static void label(FontRenderer f,String s){new Render(f).renderLivingLabel(null,s,0,0,0,64);}}

