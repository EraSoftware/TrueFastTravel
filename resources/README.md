# Fast-travel marker artwork

`fast-travel-sign.png` is the user-selected two-arrow signpost image, generated
for this mod and supplied by the user as the final selection. It is original
mod artwork, not an extracted game asset. Preserve its transparent background.

`marker.rc` embeds the PNG as RCDATA resource 201. Windows Imaging Component
decodes it at runtime and fits it into a transparent 128-pixel square, preserving
its aspect ratio. VISE registers that RGBA buffer as a custom map sprite. No
separate image file needs installing or distributing beside the ASI.

Changing this image changes the baked resource on the next build. The native
test target embeds the same resource and checks decode and transparency through
the sprite registration callback.
