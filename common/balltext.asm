# Text for the balls visualizers (balls and f18aballs), whose graphics use
# nearly the whole character set. Only the characters the text really needs
# are defined, in the character codes that the graphics leave free.
#
# void show_ball_text(void)
#
# Shows text lines 0-1 on the bottom two rows of the screen, which must be
# cleared already (spaces are not drawn).
#
# Color sets 0-29 are one target each, drawn with characters 2-7 of the set,
# so characters 0-1 of each are free (except set 0: the blank and the ball).
# Sets 30-31 are all free. That's 74 characters, so 64 (every position
# different) always fits. They are handed out from 255 down. Text in sets
# 0-29 flashes along with its target.
#
# This is all startup-only: it loads in the stack area and is gone once the
# stack grows (INITONLY in vgmweb.h), so only call it during init. It's in
# assembly because balls has less than 500 bytes there, font included.

 def show_ball_text

# the VDP layout of both players (set_graphics_raw), with the write bit
 .equ PATTERNS, 0x4800
 .equ TEXTNAMES, 0x42c0          # row 22

# text block lines 0-1
 .equ TEXT, 0xff80
 .equ TEXTEND, TEXT+64

 .section .initonly,"ax"

# r1 = text position           r2 = next character code (MSB)
# r3 = text character (MSB)    r4 = GROM font address for char 0
# r8 = return address          r0,r5,r7 = work
show_ball_text:
  mov  r11, r8

# find the console font the same way as libti99 gplvdp(): >0018 is a GPL
# branch to a MOVE that has the font address 3 bytes in
  li   r0, >0018
  bl   @gromword
  andi r0, >1fff
  ai   r0, 3
  bl   @gromword
  mov  r0, r4
  ai   r4, -224         # (32*7) font starts at space, 7 bytes each

  li   r1, TEXT
  li   r2, >ff00

nextchar:
  clr  r3
  movb *r1, r3
  ci   r3, >2000
  jle  done            # space or not printable - leave it blank
  ci   r3, >7e00
  jh   done

# if it was in the text before this point, it's already done
  li   r5, TEXT
search:
  cb   *r5+, r3
  jne  search
  dec  r5
  c    r5, r1
  jne  done

# find the next free code: 240 and up, or the first two in a set
findfree:
  ci   r2, >f000
  jhe  define
  mov  r2, r5
  andi r5, >0600
  jeq  define
  ai   r2, ->0100
  jmp  findfree

# copy the pattern
define:
  mov  r2, r0
  srl  r0, 5           # code * 8
  ai   r0, PATTERNS
  bl   @vdpwrite
  ci   r3, >6000
  jl   gromfont

  mov  r3, r5
  srl  r5, 5
  ai   r5, lowerfont-768   # (96*8)
  li   r7, 8
lowerloop:
  movb *r5+, @>8c00
  dec  r7
  jne  lowerloop
  jmp  draw

gromfont:
  mov  r3, r5
  swpb r5
  mov  r5, r0
  sla  r0, 3
  s    r5, r0          # char * 7
  a    r4, r0
  movb r0, @>9c02
  swpb r0
  movb r0, @>9c02
  li   r7, 7
gromloop:
  movb @>9800, @>8c00
  dec  r7
  jne  gromloop
  movb r7, @>8c00      # blank row at the bottom to line up with lowercase

# draw it everywhere it's used, from here on
draw:
  mov  r1, r5
drawloop:
  cb   *r5+, r3
  jne  drawnext
  mov  r5, r0
  ai   r0, TEXTNAMES-TEXT-1    # r5 is already one past
  bl   @vdpwrite
  movb r2, @>8c00
drawnext:
  ci   r5, TEXTEND
  jne  drawloop
  ai   r2, ->0100

done:
  inc  r1
  ci   r1, TEXTEND
  jne  nextchar
  b    *r8

# set the VDP address in r0 (write bit included)
vdpwrite:
  swpb r0
  movb r0, @>8c02
  swpb r0
  movb r0, @>8c02
  b    *r11

# read the word at GROM address r0 into r0
gromword:
  movb r0, @>9c02
  swpb r0
  movb r0, @>9c02
  movb @>9800, r0
  swpb r0
  movb @>9800, r0
  swpb r0
  b    *r11

# true lowercase from libti99 vdp_charsetlc.c, chars 96-126
lowerfont:
  byte >20,>10,>08,>00,>00,>00,>00,>00   # `
  byte >00,>00,>38,>04,>3C,>44,>3C,>00   # a
  byte >40,>40,>78,>44,>44,>44,>78,>00   # b
  byte >00,>00,>38,>44,>40,>40,>38,>00   # c
  byte >04,>04,>3C,>44,>44,>44,>3C,>00   # d
  byte >00,>00,>38,>44,>7C,>40,>38,>00   # e
  byte >0C,>10,>38,>10,>10,>10,>10,>00   # f
  byte >00,>00,>3C,>44,>44,>3C,>04,>38   # g
  byte >40,>40,>78,>44,>44,>44,>44,>00   # h
  byte >10,>00,>10,>10,>10,>10,>38,>00   # i
  byte >08,>00,>08,>08,>08,>08,>48,>30   # j
  byte >40,>40,>44,>48,>70,>48,>44,>00   # k
  byte >30,>10,>10,>10,>10,>10,>38,>00   # l
  byte >00,>00,>68,>54,>54,>54,>54,>00   # m
  byte >00,>00,>58,>64,>44,>44,>44,>00   # n
  byte >00,>00,>38,>44,>44,>44,>38,>00   # o
  byte >00,>00,>78,>44,>44,>44,>78,>40   # p
  byte >00,>00,>3C,>44,>44,>44,>3C,>04   # q
  byte >00,>00,>28,>34,>20,>20,>20,>00   # r
  byte >00,>00,>3C,>40,>38,>04,>78,>00   # s
  byte >00,>10,>38,>10,>10,>10,>0C,>00   # t
  byte >00,>00,>44,>44,>44,>4C,>34,>00   # u
  byte >00,>00,>44,>44,>44,>28,>10,>00   # v
  byte >00,>00,>54,>54,>54,>54,>28,>00   # w
  byte >00,>00,>44,>28,>10,>28,>44,>00   # x
  byte >00,>00,>44,>44,>44,>3C,>04,>38   # y
  byte >00,>00,>7C,>08,>10,>20,>7C,>00   # z
  byte >00,>0C,>10,>10,>20,>10,>10,>0C   # {
  byte >00,>10,>10,>10,>00,>10,>10,>10   # |
  byte >00,>60,>10,>10,>08,>10,>10,>60   # }
  byte >00,>00,>20,>54,>08,>00,>00,>00   # ~
