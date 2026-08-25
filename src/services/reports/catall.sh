#!/bin/bash

OUTPUT_FILE="combined_code.txt"

# Удаляем старый файл, если существует
rm -f "$OUTPUT_FILE"

# Находим все .cpp и .h файлы и объединяем их
find . -type f \( -name "*.cpp" -o -name "*.h" \) | sort | while read -r file; do
    echo "========================================" >> "$OUTPUT_FILE"
    echo "Файл: $file" >> "$OUTPUT_FILE"
    echo "========================================" >> "$OUTPUT_FILE"
    echo "" >> "$OUTPUT_FILE"
    cat "$file" >> "$OUTPUT_FILE"
    echo "" >> "$OUTPUT_FILE"
    echo "" >> "$OUTPUT_FILE"
done

echo "Готово! Файлы объединены в $OUTPUT_FILE"
