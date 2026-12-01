---
status: accepted
---
# Derive brightness from adapted illuminance

Filter the logarithm of lux to approximate how the eye adapts. Map that adapted value to luminance with a power law. Keep adjustments monotonic at both the dim and bright ends of the curve and limit each step proportionally so it has similar apparent size across the range. Hold off a movement opposite a manual correction immediately after the user makes it.

Use the dark theme in charger mode so the unattended display does not light a room at night. Keep enough fill visible at zero charge to show that the battery is present. Clip a contrasting copy of the percentage to the fill so digits remain legible across its edge.
