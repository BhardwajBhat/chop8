#include "raylib.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define MEMORY_SIZE 4096
#define DISPLAY_WIDTH 64
#define DISPLAY_HEIGHT 32
#define SCALE 15
#define SCREEN_WIDTH (DISPLAY_WIDTH * SCALE)
#define SCREEN_HEIGHT (DISPLAY_HEIGHT * SCALE)

typedef struct Chip8 {
  uint8_t memory[MEMORY_SIZE];
  uint8_t V[16];
  uint16_t I;
  uint16_t pc;
  uint8_t sp;
  uint16_t stack[16];
  uint8_t delay_timer;
  uint8_t sound_timer;
  uint8_t display[DISPLAY_HEIGHT][DISPLAY_WIDTH];
  int draw_flag;
} Chip8;

// CHIP-8 font set (0-F)
static const uint8_t font_set[80] = {
    0xF0, 0x90, 0x90, 0x90, 0xF0, // 0
    0x20, 0x60, 0x20, 0x20, 0x70, // 1
    0xF0, 0x10, 0xF0, 0x80, 0xF0, // 2
    0xF0, 0x10, 0xF0, 0x10, 0xF0, // 3
    0x90, 0x90, 0xF0, 0x10, 0x10, // 4
    0xF0, 0x80, 0xF0, 0x10, 0xF0, // 5
    0xF0, 0x80, 0xF0, 0x90, 0xF0, // 6
    0xF0, 0x10, 0x20, 0x40, 0x40, // 7
    0xF0, 0x90, 0xF0, 0x90, 0xF0, // 8
    0xF0, 0x90, 0xF0, 0x10, 0xF0, // 9
    0xF0, 0x90, 0xF0, 0x90, 0x90, // A
    0xE0, 0x90, 0xE0, 0x90, 0xE0, // B
    0xF0, 0x80, 0x80, 0x80, 0xF0, // C
    0xE0, 0x90, 0x90, 0x90, 0xE0, // D
    0xF0, 0x80, 0xF0, 0x80, 0xF0, // E
    0xF0, 0x80, 0xF0, 0x80, 0x80, // F
};

void chip8_init(Chip8 *chip8) {
  memset(chip8, 0, sizeof(Chip8));
  chip8->pc = 0x200;

  memcpy(&chip8->memory[0x50], font_set, sizeof(font_set));
}

int chip8_load_rom(Chip8 *chip8, const char *filename) {
  FILE *file;
  errno_t err = fopen_s(&file, filename, "rb");
  if (!file) {
    printf("Error: Could not open ROM file '%s'\n", filename);
    return 0;
  }

  fseek(file, 0, SEEK_END);
  long file_size = ftell(file);
  fseek(file, 0, SEEK_SET);

  size_t bytes_read = fread(&chip8->memory[0x200], 1, file_size, file);
  fclose(file);

  printf("Loaded ROM: %s (%zu bytes)\n", filename, bytes_read);
  return 1;
}

void chip8_clear_screen(Chip8 *chip8) {
  memset(chip8->display, 0, sizeof(chip8->display));
  chip8->draw_flag = 1;
}

void chip8_execute_opcode(Chip8 *chip8, uint16_t opcode) {
  uint16_t nnn = opcode & 0x0FFF;
  uint8_t n = opcode & 0x000F;
  uint8_t x = (opcode & 0x0F00) >> 8;
  uint8_t y = (opcode & 0x00F0) >> 4;
  uint8_t kk = opcode & 0x00FF;
  uint8_t first_nibble = (opcode & 0xF000) >> 12;

  switch (first_nibble) {
  case 0x0:
    if (opcode == 0x00E0) {
      // 00E0: Clear screen
      chip8_clear_screen(chip8);
      chip8->pc += 2;
    } else if (opcode == 0x00EE) {
      // 00EE: Return from subroutine
      chip8->sp -= 1;
      chip8->pc = chip8->stack[chip8->sp];
      chip8->pc += 2;
    } else {
      printf("Unknown opcode: 0x%04X\n", opcode);
      chip8->pc += 2;
    }
    break;

  case 0x1:
    // 1NNN: Jump to address NNN
    chip8->pc = nnn;
    break;

  case 0x2:
    // 2NNN: Call subroutine at NNN
    chip8->stack[chip8->sp] = chip8->pc;
    chip8->sp += 1;
    chip8->pc = nnn;
    break;

  case 0x3:
    // 3XNN: Skip next instruction if VX == NN
    if (chip8->V[x] == kk) {
      chip8->pc += 4;
    } else {
      chip8->pc += 2;
    }
    break;

  case 0x4:
    // 4XNN: Skip next instruction if VX != NN
    if (chip8->V[x] != kk) {
      chip8->pc += 4;
    } else {
      chip8->pc += 2;
    }
    break;

  case 0x5:
    // 5XY0: Skip next instruction if VX == VY
    if (n == 0) {
      if (chip8->V[x] == chip8->V[y]) {
        chip8->pc += 4;
      } else {
        chip8->pc += 2;
      }
    } else {
      printf("Unknown opcode: 0x%04X\n", opcode);
      chip8->pc += 2;
    }
    break;

  case 0x6:
    // 6XNN: Set VX to NN
    chip8->V[x] = kk;
    chip8->pc += 2;
    break;

  case 0x7:
    // 7XNN: Add NN to VX
    chip8->V[x] = (chip8->V[x] + kk) & 0xFF;
    chip8->pc += 2;
    break;

  case 0x8: {
    switch (n) {
    case 0x0:
      // 8XY0: Set VX = VY
      chip8->V[x] = chip8->V[y];
      chip8->pc += 2;
      break;
    case 0x1:
      // 8XY1: Set VX = VX OR VY
      chip8->V[x] |= chip8->V[y];
      chip8->pc += 2;
      break;
    case 0x2:
      // 8XY2: Set VX = VX AND VY
      chip8->V[x] &= chip8->V[y];
      chip8->pc += 2;
      break;
    case 0x3:
      // 8XY3: Set VX = VX XOR VY
      chip8->V[x] ^= chip8->V[y];
      chip8->pc += 2;
      break;
    case 0x4: {
      // 8XY4: Set VX = VX + VY, set VF = carry
      uint16_t sum = chip8->V[x] + chip8->V[y];
      chip8->V[0xF] = sum > 0xFF ? 1 : 0;
      chip8->V[x] = sum & 0xFF;
      chip8->pc += 2;
      break;
    }
    case 0x5:
      // 8XY5: Set VX = VX - VY, set VF = NOT borrow
      chip8->V[0xF] = chip8->V[x] >= chip8->V[y] ? 1 : 0;
      chip8->V[x] -= chip8->V[y];
      chip8->pc += 2;
      break;
    case 0x6:
      // 8XY6: Set VX = VX SHR 1
      chip8->V[0xF] = chip8->V[x] & 0x1;
      chip8->V[x] >>= 1;
      chip8->pc += 2;
      break;
    case 0x7:
      // 8XY7: Set VX = VY - VX, set VF = NOT borrow
      chip8->V[0xF] = chip8->V[y] >= chip8->V[x] ? 1 : 0;
      chip8->V[x] = chip8->V[y] - chip8->V[x];
      chip8->pc += 2;
      break;
    case 0xE:
      // 8XYE: Set VX = VX SHL 1
      chip8->V[0xF] = (chip8->V[x] & 0x80) >> 7;
      chip8->V[x] <<= 1;
      chip8->pc += 2;
      break;
    default:
      printf("Unknown opcode: 0x%04X\n", opcode);
      chip8->pc += 2;
      break;
    }
    break;
  }

  case 0xA:
    // ANNN: Set I to NNN
    chip8->I = nnn;
    chip8->pc += 2;
    break;

  case 0xD: {
    // DXYN: Draw sprite at (VX, VY) with N bytes of sprite data
    uint8_t x_pos = chip8->V[x] % DISPLAY_WIDTH;
    uint8_t y_pos = chip8->V[y] % DISPLAY_HEIGHT;
    uint8_t height = n;

    chip8->V[0xF] = 0;

    for (int row = 0; row < height; row++) {
      if (y_pos + row >= DISPLAY_HEIGHT)
        break;

      uint8_t sprite_byte = chip8->memory[chip8->I + row];

      for (int col = 0; col < 8; col++) {
        if (x_pos + col >= DISPLAY_WIDTH)
          break;

        uint8_t pixel = (sprite_byte >> (7 - col)) & 1;

        if (pixel) {
          if (chip8->display[y_pos + row][x_pos + col] == 1) {
            chip8->V[0xF] = 1;
          }
          chip8->display[y_pos + row][x_pos + col] ^= 1;
        }
      }
    }

    chip8->draw_flag = 1;
    chip8->pc += 2;
    break;
  }

  case 0xF:
    switch (kk) {
    case 0x07:
      // FX07: Set VX = delay timer
      chip8->V[x] = chip8->delay_timer;
      chip8->pc += 2;
      break;
    case 0x0A:
      // FX0A: Wait for key press
      printf("Keyboard Not Done\n");
      chip8->pc += 2;
      break;
    case 0x15:
      // FX15: Set delay timer = VX
      chip8->delay_timer = chip8->V[x];
      chip8->pc += 2;
      break;
    case 0x18:
      // FX18: Set sound timer = VX
      chip8->sound_timer = chip8->V[x];
      chip8->pc += 2;
      break;
    case 0x1E:
      // FX1E: Set I = I + VX
      chip8->I += chip8->V[x];
      chip8->pc += 2;
      break;
    case 0x29:
      // FX29: Set I = location of sprite for digit VX
      chip8->I = 0x50 + chip8->V[x] * 5;
      chip8->pc += 2;
      break;
    case 0x33:
      // FX33: Store BCD representation of VX
      chip8->memory[chip8->I] = chip8->V[x] / 100;
      chip8->memory[chip8->I + 1] = (chip8->V[x] / 10) % 10;
      chip8->memory[chip8->I + 2] = chip8->V[x] % 10;
      chip8->pc += 2;
      break;
    case 0x55:
      // FX55: Store registers V0 through VX in memory
      for (int i = 0; i <= x; i++) {
        chip8->memory[chip8->I + i] = chip8->V[i];
      }
      chip8->pc += 2;
      break;
    case 0x65:
      // FX65: Read registers V0 through VX from memory
      for (int i = 0; i <= x; i++) {
        chip8->V[i] = chip8->memory[chip8->I + i];
      }
      chip8->pc += 2;
      break;
    default:
      printf("Unknown opcode: 0x%04X\n", opcode);
      chip8->pc += 2;
      break;
    }
    break;

  default:
    printf("Unknown Opcode: 0x%04X\n", opcode);
    chip8->pc += 2;
    break;
  }
}

void chip8_cycle(Chip8 *chip8) {
  uint16_t opcode =
      (chip8->memory[chip8->pc] << 8) | chip8->memory[chip8->pc + 1];
  chip8_execute_opcode(chip8, opcode);
}

void chip8_draw(Chip8 *chip8) {
  ClearBackground(BLACK);

  for (int y = 0; y < DISPLAY_HEIGHT; y++) {
    for (int x = 0; x < DISPLAY_WIDTH; x++) {
      if (chip8->display[y][x]) {
        DrawRectangle(x * SCALE, y * SCALE, SCALE, SCALE, WHITE);
      }
    }
  }

  chip8->draw_flag = 0;
}

int main(int argc, char *argv[]) {
  if (argc < 2) {
    printf("Usage: %s <rom_file>\n", argv[0]);
    printf("Example: %s PONG.ch8\n", argv[0]);
    return 1;
  }

  Chip8 chip8;
  chip8_init(&chip8);

  if (!chip8_load_rom(&chip8, argv[1])) {
    return 1;
  }

  InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "CHIP-8 Emulator");
  SetTargetFPS(60);

  while (!WindowShouldClose()) {
    // Execute multiple cycles per frame
    for (int i = 0; i < 10; i++) {
      chip8_cycle(&chip8);
    }

    // Update timers at 60Hz
    if (chip8.delay_timer > 0) {
      chip8.delay_timer--;
    }
    if (chip8.sound_timer > 0) {
      chip8.sound_timer--;
      // TODO: Play beep sound
    }

    // Draw
    BeginDrawing();
    chip8_draw(&chip8);
    EndDrawing();
  }

  CloseWindow();
  return 0;
}
