// COM objects that the program itself wrote: a table of its own functions, called by the kit.
#ifndef CONVERT_COM_GUEST_H
#define CONVERT_COM_GUEST_H

#include "bridge.h"

#include <string>

bool com_guest_readable(uint32_t at, uint32_t bytes); // every page of it

// Calls a method of an object that the program holds, its own or one of the kit's, by its place in the table. False, and
// nothing is called, when the object, its table or the function is not a real one, or on a thread other than the program's:
// the kit's sound and video threads cannot run its code.
bool com_guest_call(uint32_t object, uint32_t slot, const uint32_t *args, int count, uint32_t *result = nullptr);

bool com_guest_is_object(uint32_t address); // its table starts with three functions, as IUnknown's does

// What the kit holds in place of the program's object: IUnknown's three methods, which call the program's. The same address
// always gives the same one, and it stays for good, since the kit may keep it longer than the program keeps its object.
// Null when there is no object there. The bridge gives this only to calls that use nothing but IUnknown.
IUnknown *com_guest_object(uint32_t address);
uint32_t com_guest_address(const IUnknown *object); // the other way, or 0

// The program's ID3DXInclude.
class GuestInclude {
  public:
    explicit GuestInclude(uint32_t object);
    explicit operator bool() const { return object_ != 0; } // the program gave one
    bool valid() const { return valid_; }
    // The text is copied out; the program's pointer to it is for close() and for the files that this one includes.
    bool open(bool system, const std::string &name, uint32_t parent, std::string &text, uint32_t &data) const;
    void close(uint32_t data) const;

  private:
    uint32_t object_;
    bool valid_;
};

#endif
