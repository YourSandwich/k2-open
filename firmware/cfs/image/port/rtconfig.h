/* RT-Thread 5.0.2 as cfs0_153 configures it, each value read from stock's image (the address after it, or the name of
 * the stock table it stands in); board.c checks the kernel's object sizes against stock's own object table. GPLv3. */
#ifndef RT_CONFIG_H__
#define RT_CONFIG_H__

/* kernel */
#define RT_NAME_MAX 8                    /* 0x08021026, rt_object_init's rt_strncpy */
#define RT_ALIGN_SIZE 8                  /* 0x080205e0, rt_system_heap_init's rounding */
#define RT_THREAD_PRIORITY_32
#define RT_THREAD_PRIORITY_MAX 32        /* 0x0801d748, tidle0 at 31 */
#define RT_TICK_PER_SECOND 1000          /* 0x0801a88a, SysTick's reload SystemCoreClock / 1000 - 1 */
#define RT_USING_OVERFLOW_CHECK          /* 0x08021576, _scheduler_stack_check */
#define RT_USING_HOOK                    /* 0x0801f150 */
#define RT_HOOK_USING_FUNC_PTR
#define RT_USING_IDLE_HOOK               /* 0x0801d648 */
#define RT_IDLE_HOOK_LIST_SIZE 4         /* 0x0801d662 */
#define IDLE_THREAD_STACK_SIZE 256       /* 0x0801d74a */
#define RT_USING_TIMER_SOFT              /* 0x08022640 */
#define RT_TIMER_THREAD_PRIO 0           /* 0x08022648 */
#define RT_TIMER_THREAD_STACK_SIZE 1024  /* 0x08022650 */
#define RT_USING_DEBUG                   /* 0x0801d802, RT_ASSERT's line numbers */
#define RT_DEBUGING_COLOR                /* 0x0801aad4 */
#define RT_DEBUGING_CONTEXT              /* 0x0801dc2c */
#define RT_USING_SEMAPHORE               /* 0x20000ab8, the object table */
#define RT_USING_MUTEX
#define RT_USING_EVENT
#define RT_USING_MAILBOX
#define RT_USING_MESSAGEQUEUE
#define RT_USING_SMALL_MEM               /* 0x08020a92; the object table has no memory pool or memheap row */
#define RT_USING_SMALL_MEM_AS_HEAP
#define RT_USING_HEAP
#define RT_USING_LIBC                    /* 0x0801fb8a, RT_ERROR 255 */
#define RT_USING_DEVICE
#define RT_USING_CONSOLE
#define RT_CONSOLEBUF_SIZE 1024          /* 0x0802009c */
#define RT_CONSOLE_DEVICE_NAME "jlinkRtt" /* 0x0801a950 */
#define RT_VER_NUM 0x50002               /* 0x08020414 */

/* start-up */
#define RT_USING_COMPONENTS_INIT         /* 0x0801d584 */
#define RT_USING_USER_MAIN
#define RT_MAIN_THREAD_STACK_SIZE 2048   /* 0x0801d5c0 */
#define RT_MAIN_THREAD_PRIORITY 10       /* 0x0801d5be */

/* shell */
#define RT_USING_FINSH
#define RT_USING_MSH
#define FINSH_USING_MSH
#define FINSH_THREAD_NAME "tshell"       /* 0x0801c2a8 */
#define FINSH_THREAD_PRIORITY 20         /* 0x0801c21a */
#define FINSH_THREAD_STACK_SIZE 4096     /* 0x0801c21c */
#define FINSH_USING_HISTORY
#define FINSH_HISTORY_LINES 5            /* 0x0801c208, sizeof(struct finsh_shell) 528 */
#define FINSH_USING_SYMTAB
#define FINSH_CMD_SIZE 80
#define MSH_USING_BUILT_IN_COMMANDS
#define FINSH_USING_DESCRIPTION
#define FINSH_ARG_MAX 10
#define FINSH_USING_OPTION_COMPLETION    /* 0x0802d790, list's option table */

/* device drivers */
#define RT_USING_DEVICE_IPC
#define RT_USING_SERIAL
#define RT_USING_SERIAL_V1
#define RT_SERIAL_USING_DMA
#define RT_SERIAL_RB_BUFSZ 1024          /* 0x0802b508, serial_configure's bufsz */
#define RT_USING_HWTIMER
#define RT_USING_I2C
#define RT_USING_I2C_BITOPS
#define RT_USING_PIN
#define RT_USING_ADC
#define RT_USING_PWM

/* chip and board */
#define __STDC_NO_ATOMICS__ 1             /* armcc has no C11 atomics; upstream then takes its own */
#define ARCH_ARM
#define ARCH_ARM_CORTEX_M
#define ARCH_ARM_CORTEX_M4
#define SOC_SERIES_GD32F30x
#define BSP_USING_UART0                  /* 0x0802b514, uart_obj */
#define BSP_USING_UART1
#define BSP_USING_UART2
#define BSP_USING_UART3
#define BSP_USING_ADC0                   /* 0x0802ac6c, adc_obj */
#define BSP_USING_ADC1
#define BSP_USING_ADC2
#define BSP_USING_HWTIMER
#define BSP_USING_HWTIMER4               /* 0x200006d8, g_gd32_hwtimer */
#define BSP_USING_I2C0                   /* 0x0802b4cc, soft_i2c_config */
#define BSP_I2C0_SCL_PIN 43
#define BSP_I2C0_SDA_PIN 44

#endif
