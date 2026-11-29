# Replay the final S3 comparison

From `firmware/`, run these commands with Python 3.10 or newer and Pillow installed.

```sh
study=tools/render-study/final
capture=$(mktemp -d)
tar -xJf "$study/report-inputs.tar.xz" -C "$capture"
python3 "$study/report.py" "$capture" --output "$capture/report.html"
cmp "$capture/report.html" tools/render-study/results/final-comparison.html
```

The archive contains the original board logs, build hashes, 200 draw times, 20 RGB565 framebuffers, 30 PNGs, and both visual score tables. The generator verifies the hardware frame CRCs, the lossless PNG conversions, and the absolute difference images. A silent `cmp` confirms a byte-for-byte match with the published report.
