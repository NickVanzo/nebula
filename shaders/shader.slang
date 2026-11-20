struct Particle {
    float3 position;
    float3 velocity;
    float4 color;
};

struct SimulationParameters {
    float deltaTimeMs;
    uint particleCount;
    float4x4 viewProjection;
};

[[vk::binding(0, 0)]] ConstantBuffer<SimulationParameters> simulation;
[[vk::binding(1, 0)]] StructuredBuffer<Particle> particlesIn;
[[vk::binding(2, 0)]] RWStructuredBuffer<Particle> particlesOut;

struct VertexOutput {
    float4 position : SV_Position;
    float4 color : COLOR;
    float pointSize : SV_PointSize;
};

[shader("vertex")]
VertexOutput vertMain(float3 position : POSITION, float4 color : COLOR) {
    VertexOutput output;
    output.position = mul(simulation.viewProjection, float4(position, 1.0));
    output.color = color;
    output.pointSize = 4.0;
    return output;
}

[shader("fragment")]
float4 fragMain(float4 color : COLOR) : SV_Target {
    return color;
}

[shader("compute")]
[numthreads(256, 1, 1)]
void compMain(uint3 threadId : SV_DispatchThreadID) {
    uint index = threadId.x;
    if (index >= simulation.particleCount) return;
    Particle particle = particlesIn[index];
    particle.position += particle.velocity * simulation.deltaTimeMs;
    if (abs(particle.position.x) >= 100.0) particle.velocity.x *= -1.0;
    if (abs(particle.position.y) >= 100.0) particle.velocity.y *= -1.0;
    if (abs(particle.position.z) >= 100.0) particle.velocity.z *= -1.0;
    particlesOut[index] = particle;
}
