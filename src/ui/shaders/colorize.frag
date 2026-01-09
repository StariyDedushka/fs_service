#version 440

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec4 newColor;
    float alphaThreshold;  // Порог (например 0.99)
};

layout(binding = 1) uniform sampler2D source;

void main() {
    vec4 tex = texture(source, qt_TexCoord0);
    
    // Изменяем цвет если альфа выше порога
    if (tex.a >= alphaThreshold) {
        fragColor = vec4(newColor.rgb, tex.a) * qt_Opacity;
    } else {
        // Оставляем оригинальный цвет
        fragColor = tex * qt_Opacity;
    }
}
