	.option norvc
	.option norelax
/* user1_srodata's 16 bytes, which no unit reads, as zeros: .bss keeps stock's address after them. */
	.section .srodata.user1_standin, "a", @progbits
	.p2align 2
	.global user1_srodata
user1_srodata:
	.zero 16
	.section .sbss.user1_standin, "aw", @nobits
	.p2align 2
	.global user1_sbss
user1_sbss:
	.global rs485_tx_off
	.type rs485_tx_off, @object
	.size rs485_tx_off, 2
rs485_tx_off:
	.skip 2
	.global rs485_dma_used
	.type rs485_dma_used, @object
	.size rs485_dma_used, 2
rs485_dma_used:
	.skip 2
#if MOT_VARIANT == 22
	.global rs485_dbuf_idx
	.type rs485_dbuf_idx, @object
	.size rs485_dbuf_idx, 2
rs485_dbuf_idx:
	.skip 2
#endif
/* From here each small static is its own section, named as GCC names a C definition's, and Link.ld places it at its
   stock slot by that name; the build sets C_<unit> for each unit with C, whose file then defines the static. */
#ifndef C_fn_076e2
	.section .sbss.rs485_out_len, "aw", @nobits
	.p2align 1
	.global rs485_out_len
	.type rs485_out_len, @object
	.size rs485_out_len, 2
rs485_out_len:
	.skip 2
#endif
#ifndef C_fn_07796
	.section .sbss.ftoa_idx, "aw", @nobits
	.p2align 1
	.global ftoa_idx
	.type ftoa_idx, @object
	.size ftoa_idx, 2
ftoa_idx:
	.skip 2
#endif
	.section .sbss.store_erase_addr, "aw", @nobits
	.p2align 2
	.global store_erase_addr
	.type store_erase_addr, @object
	.size store_erase_addr, 4
store_erase_addr:
	.skip 4
#ifndef C_fn_0af2c
	.section .sbss.store_tick, "aw", @nobits
	.p2align 1
	.global store_tick
	.type store_tick, @object
	.size store_tick, 2
store_tick:
	.skip 2
#endif
	.section .sbss.store_peek, "aw", @nobits
	.p2align 2
	.global store_peek
	.type store_peek, @object
	.size store_peek, 4
store_peek:
	.skip 4
#ifndef C_fn_0e8fe
	.section .sbss.rl_src, "aw", @nobits
	.p2align 2
	.global rl_src
	.type rl_src, @object
	.size rl_src, 4
rl_src:
	.skip 4
#endif
#ifndef C_fn_0f854
	.section .sbss.control_toggle_frame, "aw", @nobits
	.p2align 1
	.global control_toggle_frame
	.type control_toggle_frame, @object
	.size control_toggle_frame, 2
control_toggle_frame:
	.skip 2
#endif
#ifndef C_fn_0f854
	.section .sbss.control_toggle_shell, "aw", @nobits
	.p2align 1
	.global control_toggle_shell
	.type control_toggle_shell, @object
	.size control_toggle_shell, 2
control_toggle_shell:
	.skip 2
#endif
#ifndef C_fn_0f010
	.section .sbss.help_show_sub, "aw", @nobits
	.p2align 1
	.global help_show_sub
	.type help_show_sub, @object
	.size help_show_sub, 2
help_show_sub:
	.skip 2
#endif
#ifndef C_fn_0bc72
	.section .sbss.adc_cal_sum_a, "aw", @nobits
	.p2align 2
	.global adc_cal_sum_a
	.type adc_cal_sum_a, @object
	.size adc_cal_sum_a, 4
adc_cal_sum_a:
	.skip 4
#endif
#ifndef C_fn_0bc72
	.section .sbss.adc_cal_sum_b, "aw", @nobits
	.p2align 2
	.global adc_cal_sum_b
	.type adc_cal_sum_b, @object
	.size adc_cal_sum_b, 4
adc_cal_sum_b:
	.skip 4
#endif
#ifndef C_fn_0f010
	.section .sbss.help_show_pos, "aw", @nobits
	.p2align 1
	.global help_show_pos
	.type help_show_pos, @object
	.size help_show_pos, 2
help_show_pos:
	.skip 2
#endif
#ifndef C_fn_0e8fe
	.section .sbss.rl_dst, "aw", @nobits
	.p2align 2
	.global rl_dst
	.type rl_dst, @object
	.size rl_dst, 4
rl_dst:
	.skip 4
#endif
#ifndef C_fn_0bc72
	.section .sbss.adc_cal_state, "aw", @nobits
	.p2align 1
	.global adc_cal_state
	.type adc_cal_state, @object
	.size adc_cal_state, 2
adc_cal_state:
	.skip 2
#endif
#ifndef C_fn_0dc40
	.section .sbss.version_line, "aw", @nobits
	.p2align 1
	.global version_line
	.type version_line, @object
	.size version_line, 2
version_line:
	.skip 2
#endif
#ifndef C_fn_0bc72
	.section .sbss.adc_cal_count, "aw", @nobits
	.p2align 1
	.global adc_cal_count
	.type adc_cal_count, @object
	.size adc_cal_count, 2
adc_cal_count:
	.skip 2
#endif
#ifndef C_fn_0f010
	.section .sbss.help_show_chunk, "aw", @nobits
	.p2align 1
	.global help_show_chunk
	.type help_show_chunk, @object
	.size help_show_chunk, 2
help_show_chunk:
	.skip 2
#endif
#ifndef C_fn_0f010
	.section .sbss.help_show_step, "aw", @nobits
	.p2align 1
	.global help_show_step
	.type help_show_step, @object
	.size help_show_step, 2
help_show_step:
	.skip 2
#endif
#ifndef C_fn_0f010
	.section .sbss.help_show_len, "aw", @nobits
	.p2align 1
	.global help_show_len
	.type help_show_len, @object
	.size help_show_len, 2
help_show_len:
	.skip 2
#endif
#ifndef C_fn_0e4f0
	.section .sbss.ident_retry, "aw", @nobits
	.p2align 0
	.global ident_retry
	.type ident_retry, @object
	.size ident_retry, 1
ident_retry:
	.skip 1
#endif
	.section .sbss.user1_pad_end, "aw", @nobits
	.skip 1
	.section .bss.user1_standin, "aw", @nobits
	.p2align 2
	.global user1_bss
user1_bss:
	.global rs485_rx
	.type rs485_rx, @object
	.size rs485_rx, 100
rs485_rx:
	.skip 100
#if MOT_VARIANT == 22
	.global rs485_dbuf
	.type rs485_dbuf, @object
	.size rs485_dbuf, 512
rs485_dbuf:
#endif
	.global rs485_tx_dma
	.type rs485_tx_dma, @object
	.size rs485_tx_dma, 256
rs485_tx_dma:
	.skip 256
	.global rs485_out
	.type rs485_out, @object
	.size rs485_out, 256
rs485_out:
	.skip 256
	.global out_text
	.type out_text, @object
	.size out_text, 256
out_text:
	.skip 256
	.global ftoa_buf
	.type ftoa_buf, @object
	.size ftoa_buf, 60
ftoa_buf:
	.skip 60
