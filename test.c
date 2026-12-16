#include "drive.c"
#include <assert.h>
static HANDLE temporary(WCHAR *name) {
  return CreateFileW(name, GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_NEW,
                     FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE,
                     NULL);
}
int main(void) {
  HANDLE a = temporary(L"lf-source.tmp"), b = temporary(L"lf-dest.tmp");
  assert(a != BAD && b != BAD);
  length = BLOCK + 131;
  BYTE *p = malloc(length + 4096), *q = malloc(length + 4096);
  for (unsigned i = 0; i < length; i++)
    p[i] = (i * 71 + 33) % 253;
  DWORD n;
  assert(WriteFile(a, p, length, &n, NULL) && n == length);
  for (int s = 512; s <= 4096; s *= 8) {
    SetFilePointer(a, 0, NULL, FILE_BEGIN);
    SetFilePointer(b, 0, NULL, FILE_BEGIN);
    assert(copyImage(a, b, s));
    SetFilePointer(b, 0, NULL, FILE_BEGIN);
    assert(ReadFile(b, q, length + 4096, &n, NULL) && n == BLOCK + s);
    assert(!memcmp(p, q, length));
    for (unsigned i = length; i < n; i++)
      assert(q[i] == 0);
  }
  cancel = 1;
  SetFilePointer(b, 0, NULL, FILE_BEGIN);
  assert(!copyImage(a, b, 512));
  assert(SetFilePointer(b, 0, NULL, FILE_CURRENT) == 0);
  CloseHandle(a);
  CloseHandle(b);
  free(p);
  free(q);
  strcpy(output, "7 1 64000000000 "
                 "0123456789ABCDEF0123456789ABCDEF0123456789ABCDEF0123456789ABC"
                 "DEF USB Test E:\r\n0 0 980000000000 "
                 "1123456789ABCDEF0123456789ABCDEF0123456789ABCDEF0123456789ABC"
                 "DEF NVMe SSD\r\n8 1 100 BAD USB\r\n");
  parseList();
  assert(count == 2 && list[0].size == 64000000000ULL && list[0].allowed &&
         !list[1].allowed && wcsstr(list[0].label, L"E:"));
  puts("PASS: multi-block copy, 512/4096 padding, cancel and disk parsing");
  wprintf(
      L"%ls",
      PRE L"function Get-Disk{[pscustomobject]@{Number=7;BusType='USB';Size=64GB;Path='demo';FriendlyName='Flash';IsBoot=$false;IsSystem=$false;IsOffline=$false;IsReadOnly=$false}};function Get-Partition{param($DiskNumber,$ErrorAction) [pscustomobject]@{DriveLetter='E'}};" SCAN L";$fake=Get-Disk;foreach($field in 'IsBoot','IsSystem','IsOffline','IsReadOnly'){$fake.$field=$true;if(safe $fake){throw $field};$fake.$field=$false};$fake.BusType='NVMe';if(safe $fake){throw 'internal'};");
  return 0;
}
