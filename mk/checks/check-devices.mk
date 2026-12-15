CHECKS += check-devices
#@ handhelds
#| the device profiles (src/device/profile.h): each one whole (named, its folders, a 4:3 or 16:9
#| screen with its glass in millimetres, every control printed once), today's answers for each
#| handheld in config/handhelds (the GKD Pixel 2, the TrimUI Brick, the TrimUI Smart Pro, the R36S,
#| the BatleXP G350, the R36S Plus:
#| a handheld with no answers in `tools/devices-check.c`'s FACTS fails) and the host's desktop (the
#| Pixel 2's, the Brick's and the Smart Pro's battery empty voltages among them: 3.45 V, 3.40 V and
#| 3.40 V; the Smart Pro's motor, LED Lights and L2+R2, Player 2 and the Link Cable over Wi-Fi as
#| the Brick's), every handheld's pad as SDL names it, Home's chord where its payload has zyhome,
#| its build its profile's device and its `.userdata` folder its id (a handheld another's image
#| carries: that image's build, its card folder naming it), each image's Shader list's pictures its
#| panels', and the choice of one by its id, as `--device` makes it; the canvas
#| (`src/canvasfit.h`): at least 1024 x 768, as wide and as high as the panel's shape on the
#| 8-unit grid (1368 x 768 on 16:9, 1024 x 1024 on 1:1), taller at its shape for a glass over
#| 52.5 mm (1624 x 912 on the Smart Pro's 61.8 mm, 1056 x 1056 on the R36S Plus's, 1184 x 888 on
#| the Brick Pro's), each handheld's canvas within the most each way at its shape, and the 4:3
#| column; and no handheld's interface physically smaller than on the smallest screen ZyperOS
#| ships: the millimetres of glass a canvas unit gets across (the lit width over the canvas's
#| width) at least the GKD Pixel 2's 48.8 mm over 1024 units, each handheld's figure printed;
#| under it its text and keys would be drawn smaller than on any shipped handheld, which needs a
#| design decision first; nor larger than on the R36S: the millimetres a unit gets up (the lit
#| height over the canvas's height) at most its 52.5 mm over 768 units, each figure printed
