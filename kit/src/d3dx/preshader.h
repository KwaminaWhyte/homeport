/* What an effect works out on the processor before it draws: the part of a shader that depends on parameters alone, and the
 * expressions of settings. */
#ifndef KIT_D3DX_PRESHADER_H
#define KIT_D3DX_PRESHADER_H

#include "constants.h"

#include <vector>

class KitPreshader {
public:
    struct Range { UINT first, count; }; /* registers of the shader that it sets */

    ~KitPreshader() { if (table) table->Release(); }
    KitPreshader() = default;
    KitPreshader(const KitPreshader &) = delete;
    KitPreshader &operator=(const KitPreshader &) = delete;

    bool read(const BYTE *data, size_t bytes); /* from its version on */
    void run(); /* from inputs to outputs */

    ID3DXConstantTable *table = nullptr; /* where the parameters stand among the inputs */
    std::vector<float> inputs, outputs;  /* four for each register */
    std::vector<Range> ranges;

private:
    enum class Place : BYTE { LITERAL = 1, INPUT = 2, OUTPUT = 4, TEMPORARY = 7 };
    struct Operand { Place place; UINT index; size_t first_step; UINT steps; }; /* steps: numbers that move the place, in registers */
    struct Instruction { UINT code, width; bool one_first; size_t operands; };

    bool operand(const DWORD *words, size_t count, size_t &at, UINT width);
    double number(const Operand &o, UINT i) const;
    size_t base(const Operand &o) const;

    std::vector<double> literals_, temporaries_;
    std::vector<Operand> operands_;
    std::vector<Instruction> instructions_;
};

#endif
