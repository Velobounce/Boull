package net.minecraft.client;

import net.minecraft.client.entity.EntityPlayerSP;
import net.minecraft.client.gui.GuiScreen;
import net.minecraft.client.multiplayer.WorldClient;

public class Minecraft {
    private net.minecraft.client.renderer.texture.TextureManager renderEngine=new net.minecraft.client.renderer.texture.TextureManager();
    public net.minecraft.client.gui.FontRenderer fontRendererObj=new net.minecraft.client.gui.FontRenderer();
    public com.google.common.util.concurrent.ListenableFuture<Object> addScheduledTask(Runnable task){task.run();return null;}

    private net.minecraft.client.multiplayer.ServerData currentServerData=new net.minecraft.client.multiplayer.ServerData();
    public net.minecraft.util.MovingObjectPosition objectMouseOver = new net.minecraft.util.MovingObjectPosition();
    public net.minecraft.util.Session session = new net.minecraft.util.Session("Original", "old", "token", "legacy");
    public static Minecraft theMinecraft = new Minecraft();
    public WorldClient theWorld = new WorldClient();
    public EntityPlayerSP thePlayer = new EntityPlayerSP();
    public GuiScreen currentScreen = null;
    public int leftClickCounter = 7;
    private static int debugFPS = 144;
}

