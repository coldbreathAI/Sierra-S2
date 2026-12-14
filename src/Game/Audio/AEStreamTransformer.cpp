#include "AEStreamTransformer.h"

void CAEStreamTransformer::Initialise()
{
    unsigned char temp[AE_STREAM_KEY_SIZE] = {0xea, 0x3b, 0xc6, 0xa2, 0x9e, 0xad, 0x12, 0xf4,
                              0x40, 0xb9, 0xdd, 0x28, 0x91, 0xe5, 0xf1, 0xfe};

    for (int i = 0; i < AE_STREAM_KEY_SIZE; i++)
    {
        key[i] = temp[i] ^ i;
    }
}

void CAEStreamTransformer::TransformBuffer(void *buffer, unsigned long bufferSize, unsigned long virtualOffset)
{
    unsigned long offset = virtualOffset;
    for (unsigned long i = 0; i < bufferSize; i++)
    {
        ((unsigned char *)buffer)[i] ^= key[offset & (AE_STREAM_KEY_SIZE - 1)];
        offset++;
    }
}
