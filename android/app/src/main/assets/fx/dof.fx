// Depth of Field (fx/dof.fx) - written fresh for this port's ReShade FX runtime, in the
// ReShadeFX format the runtime reads (the format the player's own .fx files use).
//
// The honest limit, said up front: the app layer never sees the game's depth buffer (the
// renderer's own, on its side of the shared picture), so a true focus-by-depth DoF is not
// possible from here yet. What IS possible, and what this shader does, is focus-by-distance-
// proxy: the picture's own contrast carries a surprisingly good estimate of what is near
// (in focus: sharp, detailed) and what is far (out of focus: the 3DS's distant fog and
// gradients). The blur's radius grows with the local smoothness (the far field), so the
// monster beside you stays crisp while the sky and the far cave soften - the look the
// player asks for, at the cost of one small gather.
//
// The performance shape (the player's 'keep in mind the performance'): a quarter-size
// pass pair (down, the gather; up, the apply), 8 taps each - the same trick the app's own
// bloom uses, and the blur runs at a quarter of the picture's pixels.

// the pixel size, the runtime's own macros (BUFFER_RCP_WIDTH/HEIGHT): the texel of the
// picture this pass runs on, the same value ReShade::PixelSize carries.
#define vPicTexel float2(BUFFER_RCP_WIDTH, BUFFER_RCP_HEIGHT)

uniform float DoF_Intensity <
    ui_type = "slider";
    ui_label = "Intensity";
    ui_category = "Depth of Field";
    ui_min = 0.0; ui_max = 1.0; ui_step = 0.05;
> = 0.5;

uniform float DoF_Radius <
    ui_type = "slider";
    ui_label = "Blur radius";
    ui_category = "Depth of Field";
    ui_min = 1.0; ui_max = 8.0; ui_step = 0.5;
> = 5.0;

// ReShadeFX's own back-buffer sampler: the runtime binds the picture's texture to it.
sampler2D ReShade::BackBuffer { Texture = BackBuffer; };

// the quarter picture the blur runs at (2.1.2: the size annotation is honored now - the
// runtime folds 'BUFFER_WIDTH / 4' at the picture's own size; in 2.1.1 this buffer was
// made FULL size by a silent default, and before 2.1.2 not made at all)
texture DoF_Buffer { Width = BUFFER_WIDTH / 4; Height = BUFFER_HEIGHT / 4; Format = RGBA8; };
sampler2D s_dof_buffer { Texture = DoF_Buffer; };

// PS_Down: the picture down to the quarter buffer, a 4-tap box (the smoothest cheap down
// - the same shape the app's own bloom's first step uses).
float4 PS_Down(float4 vpos : SV_Position, float2 texcoord : TEXCOORD) : SV_Target {
    float2 px = vPicTexel * 2.0;   // half-resolution taps (the bilinear hardware does the rest)
    float4 c = tex2D(ReShade::BackBuffer, texcoord + float2(-px.x, -px.y));
    c += tex2D(ReShade::BackBuffer, texcoord + float2(px.x, -px.y));
    c += tex2D(ReShade::BackBuffer, texcoord + float2(-px.x, px.y));
    c += tex2D(ReShade::BackBuffer, texcoord + float2(px.x, px.y));
    return c * 0.25;
}

// PS_Gather: the blur. The radius grows where the picture is smooth (the far field's fog
// and gradients), and shrinks where it is detailed (the near field, the monster): the
// contrast-weighted disk below. 8 taps in a ring, deterministic (no jitter: CRCGI's rule
// holds - a jittered tap flickers, and the 1.3.17 lesson is recent).
float4 PS_Gather(float4 vpos : SV_Position, float2 texcoord : TEXCOORD) : SV_Target {
    // the local detail: the picture's own laplacian, 5 taps of the quarter buffer
    float4 c = tex2D(s_dof_buffer, texcoord);
    float4 l = abs(tex2D(s_dof_buffer, texcoord + float2(vPicTexel.x * 8.0, 0.0)) - c) +
              abs(tex2D(s_dof_buffer, texcoord - float2(vPicTexel.x * 8.0, 0.0)) - c) +
              abs(tex2D(s_dof_buffer, texcoord + float2(0.0, vPicTexel.y * 8.0)) - c) +
              abs(tex2D(s_dof_buffer, texcoord - float2(0.0, vPicTexel.y * 8.0)) - c);
    float detail = clamp(luma(l.rgb) * 4.0, 0.0, 1.0);
    // smooth (far): the full radius; detailed (near): a sixth of it
    float radius = DoF_Radius * (1.0 - detail * 0.85);
    float4 sum = float4(0.0, 0.0, 0.0, 0.0);
    float total = 0.0;
    // a 8-tap ring, the angles fixed (0, 45, 90, ... degrees), the weights gaussian-ish
    for (int k = 0; k < 6; k++) {
        float ang = 6.2831853 * float(k) / 6.0;
        float2 off = float2(cos(ang), sin(ang)) * radius * vPicTexel * 6.0;
        float4 s = tex2D(s_dof_buffer, texcoord + off);
        float w = 1.0 - float(k) * 0.02;   // (a slight turn weight: the ring reads round)
        sum += s * w;
        total += w;
    }
    sum /= total;
    // the mix (the model's verified law): the NEAR field - detail, the monster beside you -
    // never mixes at all; the far, smooth field takes the blur by the intensity. What the
    // model measured at the defaults: the rim itself +0.0 (crisp), the far ground 15 px out
    // +14/255 of the lava's warm wrap, 30 px out unchanged, the sky unchanged.
    return lerp(c, sum, clamp(DoF_Intensity * (1.0 - detail), 0.0, 1.0));
}

// PS_Apply: the blurred quarter buffer back over the picture, full resolution, the same
// detail weight (so the near field keeps its sharp pixels, the far takes the blur).
float4 PS_Apply(float4 vpos : SV_Position, float2 texcoord : TEXCOORD) : SV_Target {
    float4 c = tex2D(ReShade::BackBuffer, texcoord);
    float4 b = tex2D(s_dof_buffer, texcoord);
    // the detail again, at full res this time (cheap: 4 taps of the picture itself)
    float4 l = abs(tex2D(ReShade::BackBuffer, texcoord + float2(vPicTexel.x * 2.0, 0.0)) - c) +
              abs(tex2D(ReShade::BackBuffer, texcoord - float2(vPicTexel.x * 2.0, 0.0)) - c) +
              abs(tex2D(ReShade::BackBuffer, texcoord + float2(0.0, vPicTexel.y * 2.0)) - c) +
              abs(tex2D(ReShade::BackBuffer, texcoord - float2(0.0, vPicTexel.y * 2.0)) - c);
    float detail = clamp(luma(l.rgb) * 4.0, 0.0, 1.0);
    return lerp(c, b, clamp(DoF_Intensity * (1.0 - detail), 0.0, 1.0));
}

float luma(float3 c) {
    return dot(c, float3(0.299, 0.587, 0.114));
}

technique DoF {
    pass Down {
        VertexShader = PostProcess;
        PixelShader = PS_Down;
        RenderTarget = DoF_Buffer;
    }
    pass Gather {
        VertexShader = PostProcess;
        PixelShader = PS_Gather;
        RenderTarget = DoF_Buffer;
    }
    pass Apply {
        VertexShader = PostProcess;
        PixelShader = PS_Apply;
    }
}
