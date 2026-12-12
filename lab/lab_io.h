#pragma once
#include "tx/lab_tx.h"

// Always check for an empty string before displaying or exporting.
void lab_address(const uint8_t root[32], char address[64]);
int lab_parse(const uint8_t *data, size_t len, const uint8_t pk[48],
              lab_request *req);
