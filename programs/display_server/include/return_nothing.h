/* Stock's `return;` in a function that has a result: the caller gets what is left in r0. GCC warns about it in our own
 * code and cannot be told not to; this line makes the file a system header, whose code it leaves alone. GPLv3. */
#pragma GCC system_header
#define RETURN_NOTHING return
