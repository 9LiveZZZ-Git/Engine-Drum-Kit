#pragma once

class Bitcrusher
{
public:
    void prepare (double sampleRate);
    float process (float sample);
    void setAmount (float amount);  // 0–1: 0=off, 1=extreme

private:
    float amount = 0.0f;
    float holdSample = 0.0f;
    int holdCounter = 0;
    double sampleRate = 44100.0;
};
