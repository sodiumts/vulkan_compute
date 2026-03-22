


StructuredBuffer<float> inputData;
RWStructuredBuffer<float> outputData;

[shader("compute")]
[numthreads(100, 1, 1)]
void main(uint3 dispatchThreadID : SV_DispatchThreadID) 
{
    uint idx = dispatchThreadID.x;

    outputData[idx] = inputData[idx] * 20.0f;
}
