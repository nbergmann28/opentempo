#pragma once

#include <array>
#include <cstddef>

/**
 * Fixed-size, always null-terminated string for secrets.
 *
 * The content stays in this one buffer: it never touches a heap, cannot be copied by accident and
 * is overwritten as soon as it is no longer needed.
 */
template <std::size_t Capacity> class SecretBuffer
{
  public:
    SecretBuffer() = default;
    ~SecretBuffer()
    {
        Wipe();
    }

    SecretBuffer(const SecretBuffer &) = delete;
    SecretBuffer & operator=(const SecretBuffer &) = delete;

    bool PushBack(char character)
    {
        if (length >= Capacity)
        {
            return false;
        }
        data[length++] = character;
        return true;
    }

    void PopBack()
    {
        if (length > 0)
        {
            data[--length] = '\0';
        }
    }

    // Takes over the content of another buffer, which is wiped
    void MoveFrom(SecretBuffer & other)
    {
        Wipe();
        data = other.data;
        length = other.length;
        other.Wipe();
    }

    void Wipe()
    {
        // volatile, so the compiler cannot drop the writes as dead stores
        volatile char * bytes = data.data();
        for (std::size_t i = 0; i < data.size(); i++)
        {
            bytes[i] = '\0';
        }
        length = 0;
    }

    const char * CStr() const
    {
        return data.data();
    }

    std::size_t Size() const
    {
        return length;
    }

  private:
    std::array<char, Capacity + 1> data = {};
    std::size_t length = 0;
};
