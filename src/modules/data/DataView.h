
#pragma once

#include "common/Data.h"
#include <cstddef>

namespace eve
{
namespace data
{

/**
 * @brief Contains a reference to a subsection of an existing Data object.
 * @ownership Borrows its source; neither destruction nor clone releases or copies source bytes.
 * @lifetime The source and its storage must outlive this view and every copied/cloned view.
 * Do not reassign or resize the source while views exist.
 * @thread Caller synchronizes source and view access. @reentrancy No callbacks.
 **/
class DataView : public eve::Data
{
public:
    /** @brief Borrows a nonempty bounded region. @throws eve::Exception for null source or invalid bounds. */
    DataView(Data* data, size_t offset, size_t size);
    /** @brief Data view. */
    DataView(const DataView& d);
    /** @brief Data view. */
    virtual ~DataView();

    // Implements Data.
    /** @brief Copies the view, retaining the same borrowed source. @ownership Caller deletes the returned view. */
    DataView* clone() const override;
    /** @brief Returns the data. */
    void* getData() const override;
    /** @brief Returns the size. */
    size_t getSize() const override;

private:
	Data* data;
	size_t offset;
	size_t size;

}; // DataView

} // data
} // eve
