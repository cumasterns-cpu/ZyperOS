CHECKS += check-rgb-lights
#@ handhelds
#| RGB lights (MENU > LED Lights' Color, Effect, Brightness and zones): every handheld whose profile
#| says its lights are RGB has a frame of four lights and three Brightness levels on its image's
#| board (its gauge file's FRAME, FRAME_LIGHTS, FRAME_LEVELS), and where it names zones the board's
#| FRAME_ZONES are the same words in the same order, each LED in one, each zone's row named; no
#| zones on lights that are not RGB. Each board's gauge file is read as the gauge reads it, at most
#| `LIGHTS_BOARD_MAX` - 1 bytes, and must fit whole (the Smart Pro's outgrew the gauge's old read
#| and lost the end of its FRAME_ZONES)
