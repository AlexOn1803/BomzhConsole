package javax.microedition.media;
public interface PlayerListener { String STARTED = "started", STOPPED = "stopped", END_OF_MEDIA = "endOfMedia", CLOSED = "closed", ERROR = "error", VOLUME_CHANGED = "volumeChanged", DEVICE_AVAILABLE = "deviceAvailable", DEVICE_UNAVAILABLE = "deviceUnavailable", DURATION_UPDATED = "durationUpdated"; void playerUpdate(Player p, String event, Object data); }
