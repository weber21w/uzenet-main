#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "../data/ArduGolfSaveFormat.h"

#define EEPROM_BYTES 2048u
#define UNLIMITED_WRITES 0xffffu

static const char save_ident[8] = { 'A','R','D','U','G','O','L','F' };

typedef struct
{
    uint8_t bytes[EEPROM_BYTES];
    uint16_t writes;
    uint16_t write_limit;
} eeprom_image;

typedef struct
{
    course_save_data data;
    uint16_t sequence;
    uint8_t active_slot;
    bool valid;
} loaded_save;

static uint16_t crc16(const uint8_t *p, uint16_t n)
{
    uint16_t crc = 0xffffu;
    while(n--)
    {
        uint8_t x = (uint8_t)((crc >> 8) ^ *p++);
        x ^= x >> 4;
        crc = (uint16_t)((crc << 8) ^
            ((uint16_t)x << 12) ^ ((uint16_t)x << 5) ^ (uint16_t)x);
    }
    return crc;
}

static uint16_t course_crc(const course_save_data *data)
{
    return crc16((const uint8_t*)data,
        (uint16_t)(sizeof(*data) - sizeof(data->checksum)));
}

static bool course_valid(const course_save_data *data)
{
    return memcmp(data->ident, save_ident, sizeof(save_ident)) == 0 &&
           data->checksum == course_crc(data);
}

static uint16_t record_crc(const ag_save_record *record)
{
    return crc16((const uint8_t*)record,
        (uint16_t)offsetof(ag_save_record, record_crc));
}

static bool record_valid(const ag_save_record *record)
{
    course_save_data data;
    memcpy(&data, (const uint8_t*)record + offsetof(ag_save_record, data),
           sizeof(data));
    return record->magic == AG_SAVE_RECORD_MAGIC &&
           record->version == AG_SAVE_RECORD_VERSION &&
           record->record_crc == record_crc(record) &&
           course_valid(&data);
}

static bool sequence_newer(uint16_t a, uint16_t b)
{
    return (int16_t)(a - b) > 0;
}

static course_save_data make_save(uint8_t seed)
{
    course_save_data data;
    memcpy(data.ident, save_ident, sizeof(save_ident));
    for(uint8_t i = 0; i < 18u; ++i)
    {
        data.best_game[i] = (uint8_t)(seed + i + 1u);
        data.best_holes[i] = (uint8_t)(seed + (i % 7u) + 1u);
    }
    data.num_played = (uint16_t)(100u + seed);
    data.checksum = course_crc(&data);
    return data;
}

static course_save_data make_default_save(void)
{
    course_save_data data;
    memcpy(data.ident, save_ident, sizeof(save_ident));
    memset(data.best_game, 0xff, sizeof(data.best_game));
    memset(data.best_holes, 0xff, sizeof(data.best_holes));
    data.num_played = 0u;
    data.checksum = course_crc(&data);
    return data;
}

static void eeprom_write(eeprom_image *image, uint16_t address, uint8_t value)
{
    assert(address < EEPROM_BYTES);
    if(image->writes < image->write_limit)
        image->bytes[address] = value;
    ++image->writes;
}

static loaded_save load_image(const eeprom_image *image)
{
    loaded_save result;
    memset(&result, 0, sizeof(result));
    result.active_slot = 0xffu;

    bool found = false;
    for(uint8_t slot = 0u; slot < AG_SAVE_JOURNAL_SLOTS; ++slot)
    {
        ag_save_record record;
        const uint16_t address = (uint16_t)(AG_SAVE_JOURNAL_ADDRESS +
            (uint16_t)slot * AG_SAVE_RECORD_SIZE);
        memcpy(&record, image->bytes + address, sizeof(record));
        if(!record_valid(&record))
            continue;
        if(!found || sequence_newer(record.sequence, result.sequence))
        {
            result.data = record.data;
            result.sequence = record.sequence;
            result.active_slot = slot;
            result.valid = true;
            found = true;
        }
    }
    if(found)
        return result;

    memcpy(&result.data, image->bytes + AG_SCORE_EEPROM_ADDRESS,
           sizeof(result.data));
    if(course_valid(&result.data))
    {
        result.valid = true;
        return result;
    }

    result.data = make_default_save();
    result.valid = true;
    return result;
}

static void save_image(eeprom_image *image, const loaded_save *current,
                       const course_save_data *data)
{
    assert(course_valid(data));
    ag_save_record record;
    const uint16_t next_sequence = (uint16_t)(current->sequence + 1u);
    const uint8_t target_slot = (current->active_slot < AG_SAVE_JOURNAL_SLOTS) ?
        (uint8_t)(current->active_slot ^ 1u) : 0u;
    const uint16_t address = (uint16_t)(AG_SAVE_JOURNAL_ADDRESS +
        (uint16_t)target_slot * AG_SAVE_RECORD_SIZE);

    record.magic = AG_SAVE_RECORD_MAGIC;
    record.version = AG_SAVE_RECORD_VERSION;
    record.reserved = 0u;
    record.sequence = next_sequence;
    record.data = *data;
    record.record_crc = record_crc(&record);

    eeprom_write(image, address + 0u, 0u);
    eeprom_write(image, address + 1u, 0u);
    const uint8_t *p = (const uint8_t*)&record;
    for(uint16_t i = 2u; i < AG_SAVE_RECORD_SIZE; ++i)
        eeprom_write(image, (uint16_t)(address + i), p[i]);
    eeprom_write(image, address + 0u,
        (uint8_t)(AG_SAVE_RECORD_MAGIC & 0xffu));
    eeprom_write(image, address + 1u,
        (uint8_t)(AG_SAVE_RECORD_MAGIC >> 8));
    for(uint16_t i = 0u; i < sizeof(*data); ++i)
        eeprom_write(image, (uint16_t)(AG_SCORE_EEPROM_ADDRESS + i),
                     ((const uint8_t*)data)[i]);
}

static void write_record_direct(eeprom_image *image, uint8_t slot,
                                uint16_t sequence,
                                const course_save_data *data)
{
    ag_save_record record;
    record.magic = AG_SAVE_RECORD_MAGIC;
    record.version = AG_SAVE_RECORD_VERSION;
    record.reserved = 0u;
    record.sequence = sequence;
    record.data = *data;
    record.record_crc = record_crc(&record);
    memcpy(image->bytes + AG_SAVE_JOURNAL_ADDRESS +
           (uint16_t)slot * AG_SAVE_RECORD_SIZE, &record, sizeof(record));
}

static bool same_save(const course_save_data *a, const course_save_data *b)
{
    return memcmp(a, b, sizeof(*a)) == 0;
}

int main(void)
{
    _Static_assert(sizeof(course_save_data) == 48u, "legacy layout");
    _Static_assert(sizeof(ag_save_record) == 56u, "journal layout");
    _Static_assert(AG_AUDIO_EEPROM_ADDRESS == 748u, "audio address moved");
    _Static_assert(AG_SAVE_JOURNAL_END <= EEPROM_BYTES, "journal overflow");

    eeprom_image erased;
    memset(&erased, 0xff, sizeof(erased));
    erased.write_limit = UNLIMITED_WRITES;
    loaded_save loaded = load_image(&erased);
    const course_save_data defaults = make_default_save();
    assert(loaded.valid && same_save(&loaded.data, &defaults));

    /* Patch 15 legacy records must import without migration loss. */
    const course_save_data legacy = make_save(3u);
    eeprom_image legacy_image = erased;
    memcpy(legacy_image.bytes + AG_SCORE_EEPROM_ADDRESS, &legacy, sizeof(legacy));
    loaded = load_image(&legacy_image);
    assert(same_save(&loaded.data, &legacy));
    assert(loaded.active_slot == 0xffu);

    /* First save creates a journal record and preserves the audio byte. */
    legacy_image.bytes[AG_AUDIO_EEPROM_ADDRESS] = 0x5au;
    const course_save_data first = make_save(11u);
    legacy_image.writes = 0u;
    legacy_image.write_limit = UNLIMITED_WRITES;
    save_image(&legacy_image, &loaded, &first);
    loaded = load_image(&legacy_image);
    assert(same_save(&loaded.data, &first));
    assert(loaded.active_slot == 0u && loaded.sequence == 1u);
    assert(legacy_image.bytes[AG_AUDIO_EEPROM_ADDRESS] == 0x5au);

    /* Every possible reset point during the next save retains old or new. */
    const course_save_data second = make_save(29u);
    const eeprom_image baseline = legacy_image;
    eeprom_image count_image = baseline;
    count_image.writes = 0u;
    count_image.write_limit = UNLIMITED_WRITES;
    save_image(&count_image, &loaded, &second);
    const uint16_t save_writes = count_image.writes;
    assert(save_writes == (uint16_t)(2u + (AG_SAVE_RECORD_SIZE - 2u) + 2u +
                                     sizeof(course_save_data)));

    for(uint16_t cut = 0u; cut <= save_writes; ++cut)
    {
        eeprom_image trial = baseline;
        trial.writes = 0u;
        trial.write_limit = cut;
        save_image(&trial, &loaded, &second);
        const loaded_save after = load_image(&trial);
        assert(after.valid);
        assert(same_save(&after.data, &first) || same_save(&after.data, &second));
        assert(trial.bytes[AG_AUDIO_EEPROM_ADDRESS] == 0x5au);
    }

    /* With two records, corruption of any byte in newest falls back to old. */
    eeprom_image two_records = baseline;
    two_records.writes = 0u;
    two_records.write_limit = UNLIMITED_WRITES;
    save_image(&two_records, &loaded, &second);
    const loaded_save newest = load_image(&two_records);
    assert(newest.active_slot == 1u && newest.sequence == 2u);
    for(uint16_t i = 0u; i < AG_SAVE_RECORD_SIZE; ++i)
    {
        eeprom_image corrupt = two_records;
        const uint16_t address = (uint16_t)(AG_SAVE_JOURNAL_ADDRESS +
            (uint16_t)newest.active_slot * AG_SAVE_RECORD_SIZE + i);
        corrupt.bytes[address] ^= 0x01u;
        const loaded_save fallback = load_image(&corrupt);
        assert(same_save(&fallback.data, &first));
    }

    /* Sequence comparison remains correct across 0xffff -> 0 wrap. */
    eeprom_image wrap = erased;
    write_record_direct(&wrap, 0u, 0xffffu, &first);
    write_record_direct(&wrap, 1u, 0u, &second);
    loaded = load_image(&wrap);
    assert(loaded.active_slot == 1u && loaded.sequence == 0u);
    assert(same_save(&loaded.data, &second));

    puts("PASS legacy import, journal CRC, corruption fallback, and power-cut safety");
    return 0;
}
