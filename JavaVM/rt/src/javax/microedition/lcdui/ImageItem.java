package javax.microedition.lcdui;
public class ImageItem extends Item { Image img; public ImageItem(String l, Image i, int lay, String alt) { label = l; img = i; } public Image getImage() { return img; } public void setImage(Image i) { img = i; } }
