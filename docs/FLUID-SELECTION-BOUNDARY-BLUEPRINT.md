# Fluid selection boundary prototype

12/11/2026. Keep an immutable, optional bounded 8-bit mask per experimental profiled surface. Apply fractional coverage once at deposit and block transport and drying across zero-coverage cells. Store the mask, dimensions and simulation clock in a checksummed internal payload with strict size limits; retain a reader for the existing internal v2 payload. Verify corruption, invalid boundaries, exact history restore and no escape.

This is a prototype only: coexistence of different stroke masks, alpha constraints, native .draw1 saving and application undo remain unsolved. Do not wire it into the application until these invariants and resource budgets are addressed.
