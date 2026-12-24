#pragma once
#include "common/Export.h"


#include "common/Data.h"

#include <stddef.h>

namespace eve {
namespace data {

/** @brief Independently owned in-memory byte buffer implementing eve::Data. */
class EVENGINE_API_FOUNDATION ByteData : public eve::Data {
public:
    /** @brief Allocates a zero-initialized buffer of the given size. */
    ByteData(size_t size);
    /** @brief Copies `size` bytes from `d` into a new buffer. */
    ByteData(const void *d, size_t size);
    /** @brief Takes a new[] buffer when own is true; otherwise copies the bytes. */
    ByteData(void *d, size_t size, bool own);
    /** @brief Deep-copies another buffer. */
    ByteData(const ByteData &d);
    /**
     * @brief Replaces this buffer with an independent deep copy, including self-assignment.
     * @throws eve::Exception if allocation fails; the original buffer remains unchanged.
     * @lifetime Successful assignment invalidates pointers previously returned by getData().
     * @thread Caller synchronizes concurrent access. @reentrancy No callbacks.
     * @cost Linear in source byte count and allocates once; reuse a copy for repeated reads.
     */
    ByteData &operator=(const ByteData &d);
    /** @brief Byte data. */
    virtual ~ByteData();

    /** @brief Implements eve::Data. */
    ByteData *clone() const override;
    /** @brief Returns the data. */
    void     *getData() const override;
    /** @brief Returns the size. */
    size_t    getSize() const override;

private:
    void create();

    char  *data;
    size_t size;

};  // ByteData

}  // namespace data
}  // namespace eve
