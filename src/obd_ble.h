#pragma once
// Leitor OBD2 ELM327 por Bluetooth Low Energy (roda numa tarefa propria).
void obd_begin();
void obd_diag_refresh();   // pede uma nova leitura das falhas
void obd_diag_clear();     // pede pra apagar as falhas (o app so chama depois de o usuario segurar o dedo)
