#!/bin/bash
# Настройте путь к qsb
QSB_PATH="/opt/Qt/6.10.1/gcc_64/bin/qsb"
# или
# QSB_PATH="$HOME/Qt/6.6.0/gcc_64/bin/qsb"

# Компилируем шейдер

for i in *.frag
do
$QSB_PATH --glsl "100es,120,150core" --hlsl 50 --msl 12 -o ${i}.qsb ${i} &> log.txt
if  grep -q "ERROR" log.txt
then
	echo "Шейдер не удалось скомпилировать: ${i}"
else
	echo "Шейдер скомпилирован: ${i}"
fi
done
