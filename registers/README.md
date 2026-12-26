# Modbus Registers

Register definitions for Deye inverters.

## Files

- `registers.csv` - Register definitions
- `generator.py` - Code generator from CSV

## Format

CSV format with columns:
- address, name, type, scale, unit, access, description, category

## Generation

```bash
python generator.py
```