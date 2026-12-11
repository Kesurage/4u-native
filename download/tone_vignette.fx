// Tone and Vignette (fx/tone_vignette.fx) - the second bundled shader, written fresh for
// this port's ReShade FX runtime in the format the runtime reads. Two effects the format's
// users know well, one technique each: a film tone (a gentle S-curve with a colour grade)
// and the lens vignette. Both full-res single-pass (cheap: 1 and 4 taps a pixel).

uniform float Tone_Amount <
    ui_type = "slider";
    ui_label = "Tone";
    ui_category = "Tone";
    ui_min = 0.0; ui_max = 1.0; ui_step = 0.05;
> = 0.3;

uniform float Tone_Warmth <
    ui_type = "slider";
    ui_label = "Warmth";
    ui_category = "Tone";
    ui_min = -0.5; ui_max = 0.5; ui_step = 0.05;
> = 0.1;

uniform float Vignette_Amount <
    ui_type = "slider";
    ui_label = "Vignette";
    ui_category = "Vignette";
    ui_min = 0.0; ui_max = 1.0; ui_step = 0.05;
> = 0.25;

uniform bool Tone_On <
    ui_type = "check";
    ui_label = "Tone on";
    ui_category = "Tone";
> = true;

uniform bool Vignette_On <
    ui_type = "check";
    ui_label = "Vignette on";
    ui_category = "Vignette";
> = true;

sampler2D ReShade::BackBuffer { Texture = BackBuffer; };

float4 PS_Tone(float4 vpos : SV_Position, float2 texcoord : TEXCOORD) : SV_Target {
    float4 c = tex2D(ReShade::BackBuffer, texcoord);
    if (Tone_On) {
        // the S-curve: the classic film shape, luma-only (no hue shift: the 1.3.x colour
        // grade's rule - what moves is depth, never a colour)
        float l = dot(c.rgb, float3(0.299, 0.587, 0.114));
        float s = l * l * (3.0 - 2.0 * l);
        c.rgb = lerp(c.rgb, c.rgb * (s / max(l, 0.001)), Tone_Amount);
        // the warmth: red up, blue down (or the other way, the sign)
        c.r += Tone_Warmth * 0.5 * Tone_Amount;
        c.b -= Tone_Warmth * 0.5 * Tone_Amount;
    }
    if (Vignette_On) {
        float2 d = texcoord - 0.5;
        float vig = 1.0 - dot(d, d) * Vignette_Amount * 2.0;
        c.rgb *= clamp(vig, 0.0, 1.0);
    }
    return clamp(c, 0.0, 1.0);
}

technique ToneVignette {
    pass {
        VertexShader = PostProcess;
        PixelShader = PS_Tone;
    }
}
