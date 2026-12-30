    /* The New Game GP snapshot rechecks the table and limit with CMP
     * register, memory (3B 14 07). The stock 38/39 hook handles the
     * opposite operand order. No register or device write is involved. */
    if (!is_write && (opcode[0] == 0x3A || opcode[0] == 0x3B) &&
        (opcode[1] & 0xc0) != 0xc0) {
        int width = opcode[0] == 0x3A ? 1 : access_size;
        int reg = ((opcode[1] >> 3) & 7) | (rex_r ? 8 : 0);
        int n = decode_modrm_len(opcode + 1, rex_b);
        if ((opcode[1] & 0xc7) == 4 && (opcode[2] & 7) == 5) n += 4;
        /* Without a REX prefix the upper byte registers occupy slots 4-7. */
        int high_byte = width == 1 && !has_rex && reg >= 4;
        uint64_t sign = UINT64_C(1) << (width * 8 - 1);
        uint64_t mask = sign | (sign - 1);
        uint64_t lhs = high_byte ? (*ctx_reg64(ctx, reg - 4) >> 8) : *ctx_reg64(ctx, reg);
        lhs &= mask;
        uint64_t rhs = mcpx_apu_mmio_read(g_apu_state, mmio_offset, width) & mask;
        uint64_t result = (lhs - rhs) & mask;
        /* CMP computes subtraction flags, including signed and unsigned order. */
        ctx->EFlags &= ~(0x0001 | 0x0004 | 0x0010 | 0x0040 | 0x0080 | 0x0800);
        if (lhs < rhs) ctx->EFlags |= 0x0001;
        uint8_t folded = (uint8_t)result;
        folded ^= folded >> 4;
        folded ^= folded >> 2;
        folded ^= folded >> 1;
        if (!(folded & 1)) ctx->EFlags |= 0x0004;
        if ((lhs ^ rhs ^ result) & 0x10) ctx->EFlags |= 0x0010;
        if (!result) ctx->EFlags |= 0x0040;
        if (result & sign) ctx->EFlags |= 0x0080;
        if ((lhs ^ rhs) & (lhs ^ result) & sign) ctx->EFlags |= 0x0800;
        ctx->Rip += prefix_len + 1 + n;
        g_apu_mmio_read_count++;
        return true;
    }

    /* LLVM can fold a volatile MMIO read into TEST memory, immediate.
     * Only /0 is TEST. Do not consume the other group 3 operations. */
    if (!is_write && (opcode[0] == 0xF6 || opcode[0] == 0xF7) &&
        !(opcode[1] & 0x38) && (opcode[1] & 0xc0) != 0xc0) {
        int width = opcode[0] == 0xF6 ? 1 : access_size;
        int n = decode_modrm_len(opcode + 1, rex_b);
        /* mod=00 with a SIB base of 5 carries an additional displacement. */
        if ((opcode[1] & 0xc7) == 4 && (opcode[2] & 7) == 5) n += 4;
        int immediate_bytes = width == 8 ? 4 : width;
        uint64_t mask = 0;
        for (int i = 0; i < immediate_bytes; ++i)
            mask |= (uint64_t)opcode[1 + n + i] << (8 * i);
        if (width == 8) mask = (uint64_t)(int64_t)(int32_t)mask;
        uint64_t value = mcpx_apu_mmio_read(g_apu_state, mmio_offset, width) & mask;
        /* TEST clears CF and OF, and sets SF, ZF and even parity of the low byte. */
        ctx->EFlags &= ~(0x0001 | 0x0004 | 0x0040 | 0x0080 | 0x0800);
        uint8_t folded = (uint8_t)value;
        folded ^= folded >> 4;
        folded ^= folded >> 2;
        folded ^= folded >> 1;
        if (!(folded & 1)) ctx->EFlags |= 0x0004;
        if (!value) ctx->EFlags |= 0x0040;
        if (value & (UINT64_C(1) << (width * 8 - 1))) ctx->EFlags |= 0x0080;
        ctx->Rip += prefix_len + 1 + n + immediate_bytes;
        g_apu_mmio_read_count++;
        return true;
    }
