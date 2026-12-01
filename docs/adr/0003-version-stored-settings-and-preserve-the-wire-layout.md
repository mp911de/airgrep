---
status: accepted
---
# Preserve settings and USB layouts across firmware updates

The device and each display store their settings as a versioned blob in NVS. A released layout must remain readable. Before changing the position, type, unit or meaning of a field, removing a field, or appending one, agree the version with Mark and migrate the previous layout. Changing the size alone changes how a reader interprets the blob.

The display uses a setting as soon as the pilot changes it. Delay the NVS write until changes settle so several taps share a write. Retry a failed write after the delay. Flush pending writes on an orderly restart. A panic can lose the pending changes.

NVS and the time zone table keep their flash offsets across updates. USB sends component state with the S3 ABI, including padding. Compile the size, alignment and sampled offset assertions on the host as well as the device. Read stored booleans as bytes and validate them before treating them as C++ booleans. A host reading settings from an unfamiliar firmware must reject an incompatible layout before writing it back.

Console setting commands commit immediately. Coalesce screen edits across device and display settings, flush when leaving ON, and keep the previous state if a supplied value fails validation.
