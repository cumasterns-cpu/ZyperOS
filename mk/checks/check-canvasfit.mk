CHECKS += check-canvasfit
#@ handhelds
#| the launcher's canvas on a panel (src/canvasfit.h) as the launcher, its copy onto the panel
#| (src/device/pixel2.c), Diatom and portkeys take it: each handheld's canvas from its profile's
#| shape and glass the one its panel and the same glass make, its shape whole, the least on the
#| grid whose unit is no larger on the glass than the R36S's (52.5 mm over 768), and its row's size
#| and pixels a unit (0.625 on the Pixel 2 and the R36S, 1 on the Brick, the Smart Pro's 1280x720
#| its 1624x912 canvas at 0.789, the R36S Plus's 720x720 its 1056x1056 at 0.682, the Brick Pro's
#| 1024x768 its 1184x888 at 0.865; a handheld with no row fails), a canvas of another shape at its
#| own shape in the middle, none of those programs with a panel size or scale of its own (the
#| 640x480 box, 0.625, a width over 1024), and none with a canvas from the shape alone: the
#| launcher sends Diatom the glass with each game (RUN panel_h_um=), portkeys wears the profile the
#| boot names
