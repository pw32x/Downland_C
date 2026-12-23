        .text

        .align  4
file1:      .incbin "generated/sounds/jump.raw"
fileEnd1:
        .align  4
file2:      .incbin "generated/sounds/land.raw"
fileEnd2:
        .align  4
file3:      .incbin "generated/sounds/transition.raw"
fileEnd3:
        .align  4
file4:      .incbin "generated/sounds/splat.raw"
fileEnd4:
        .align  4
file5:      .incbin "generated/sounds/pickup.raw"
fileEnd5:
        .align  4
file6:      .incbin "generated/sounds/run.raw"
fileEnd6:
        .align  4
file7:      .incbin "generated/sounds/climb_up.raw"
fileEnd7:
        .align  4
file8:      .incbin "generated/sounds/climb_down.raw"
fileEnd8:


        .align  4
        .global _soundFiles
_soundFiles:
        .long file1, fileEnd1 - file1, 22050
        .long file2, fileEnd2 - file2, 22050
        .long file3, fileEnd3 - file3, 22050
        .long file4, fileEnd4 - file4, 22050
        .long file5, fileEnd5 - file5, 22050
        .long file6, fileEnd6 - file6, 22050
        .long file7, fileEnd7 - file7, 22050
        .long file8, fileEnd8 - file8, 22050
