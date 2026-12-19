@echo off
if '%1'=='' goto error
:loop
echo \#003F00 %time:~0,5%>\\.\COM%1
timeout 5 >NUL
echo \#00003F%date%>\\.\COM%1
timeout 5 >NUL
echo \#3F0000С Новым годом!!!>\\.\COM%1
timeout 10 >NUL
goto loop
:error
echo Missing COM port number!
