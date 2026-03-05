Another World
=============

BBC Micro Version

Ported by James Watson

Re-coded using NeoRAW as reference

Installation
============

This game requires files from either the original Amiga release, or from the DOS version, it will only run from a Hard Disk Drive since
there isn't enough space on a single floppy for all the data files and I haven't implemented any method of swapping disks.

Installing DOS version
======================

Copy the contents of this disk to a folder on your ADFS hard drive, you can do
this using Disk Image Manager, Beeb Image or ADFS Explorer
 
Extract a copy of the DOS version somewhere (it doesn't work with the 15th or
20th aniversary version of the game)

Copy the files BANK01 to BANK0D into the data folder on the hard drive.
Copy MEMLIST.BIN as MEMLIST in the data folder

Installing the Amiga version
============================

Copy the contents of this disk to a folder on your ADFS hard drive, same
method as for DOS.

Extract a copy of the original Amiga version, it's best if you can find an
uncracked version of the game since it might have modified data files
and since the structure of the data files is embedded in the game if those
have been changed they wont work.

Copy the files BANK01 to BANK0D (there doesn't appear to be a BANK05 files)
into the amiga folder.

Running the game
================

Make sure you're running on the ARM Native or ARM7TDMI co-processor.

Change into the folder on the ADFS drive and run using 

*AW

This will run the DOS version with standard Beeb palette, if you like you can
add -E which will use the EGA palette, this can be toggled in game at any
time using F0.

You can also use VideoNULA or RGB2HDMI inband palette to use the original
palette, to do this add -N for VideoNULA or -H for RGB2HDMI.

To run the Amiga version of the data instead of the DOS version add -A to
the command line.

You can choose which part to start the game from by add -P <partNumber> the
parts are numbered 1-10, 1 is the copy protection screen, 2 is the intro, 
3 is the first part of the actual game, 10 is the password screen.

Enter anything you like at the copy protection screen it will always pass
correctly.

Pressing C at any point after the copy protection screen will take you to
the password entry screen where you can enter any code to continue the game.

Disassembler
============

If you are interested in the code that runs the game (the game runs in a
virtual machine) the add -d <partNumber> this will cause the code to spew
out the entire disassembly of the byte code for that part of the game,
if you do:

*SPOOL DISPART1
*AW -D -H 1
*SPOOL

You can disassemble part 1 to a file called DISPART1, this can be
done for any of the parts 1 thorugh 10, notice you should use -H since this
will switch to mode 0, whereas normally it would be in mode 2.

