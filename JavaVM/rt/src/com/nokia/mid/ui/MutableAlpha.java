package com.nokia.mid.ui;
import javax.microedition.lcdui.Image;
final class MutableAlpha { static Image make(int[] p, int w, int h) { return Image.createRGBImage(p, w, h, true); } }
