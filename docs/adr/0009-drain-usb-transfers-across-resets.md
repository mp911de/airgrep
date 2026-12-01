---
status: accepted
---
# Drain USB traffic across session changes

A session reset discards protocol state but cannot recall a packet already handed to the controller. Drain old data before issuing another request. Read whole USB packets on the host and buffer surplus bytes. Use short final packets to avoid an extra zero-length packet and completion. A bus reset can abort a transfer without a detach event.

Keep USB servicing available while subscribers execute, since subscribers may print to the console. Drain readers and writers before TinyUSB deletes the FIFO mutexes. Hold the S3 power lock while mounted, including during host suspend. Signal a detach before the ROM or application enumerates again.

The Utility talks to the ROM directly without uploading a flasher stub. Cancellation ends before the erase begins. Once it starts, finish writing and verify the digest before the chip leaves download mode. The console and installer must release their shared serial port before either reopens it.

Reset into the S3 ROM with the PHY returned to USB Serial/JTAG. On the return path clear the two USB reset-retention bits left by the ROM before starting TinyUSB. The host can otherwise keep the old enumeration until the cable is pulled. Process device updates as a whole only after checking version and CRC. A session reset takes effect after its acknowledgement. Ignore unrelated devices before requesting their USB strings because a string request opens the device.

Use nonblocking serial open because a USB port never raises carrier. A zero-byte read on a readable port means disconnect. Budget a compressed flash block for the full image time because a block of zeros may expand far beyond its compressed size. The host drains readers and queued writes before reopening the port.

SLIP frames may share one END byte. Leave it available for the next frame when consuming the previous one.
