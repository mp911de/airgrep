---
status: accepted
---
# Drive the receiver UART only while it is powered and sending

The ADSBee receives power only in ON mode. Leave transmit disconnected until a frame has arrived since power-up and within the last three seconds. Let a cancelled write drain before reattaching. On attach, send the initial command twice. Noise on the floating line may have left an incomplete command in the receiver.

Use only PPS-disciplined replies to set the clock. Take the sample with the shortest round trip to reduce transport error. Slew small corrections so the clock keeps moving forward. A GNSS position establishes a three-dimensional fix only when fresh GSA data confirms it.

The receiver's Wi-Fi slider owns the requested access-point state. A newer slider position supersedes an older one. Retry a request rejected before transmission. If transmission succeeded but no reply arrived, query the receiver before declaring the result.

The ping reply contains one receiver timestamp. Treat its receive and transmit instant as the same, and use the local monotonic clock for the endpoints of the round trip.
