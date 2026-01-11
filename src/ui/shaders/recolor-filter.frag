#version 440
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec4 targetColor;
};

layout(binding = 1) uniform sampler2D source;

void main() {
    vec4 original = texture(source, qt_TexCoord0);
    float alpha = original.a;
    
    // Применяем новый цвет с учётом альфа-канала
    vec3 finalColor = mix(vec3(1.0), targetColor.rgb, targetColor.a);
    finalColor = mix(original.rgb, finalColor, alpha);
    
    fragColor = vec4(finalColor, alpha) * qt_Opacity;
}
