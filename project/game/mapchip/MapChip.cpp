#include "MapChip.h"
#include <cassert>
#include <cmath>
#include <fstream>
#include <map>
#include <sstream>
#include <unordered_map>

namespace {

std::unordered_map<std::string, MapChipType> mapChipTable = {
    {"0", MapChipType::kBlank},
    {"1", MapChipType::kBlock},
    {"2", MapChipType::kDamageBlock},
};
}

void MapChip::ResetMapChipData()
{
    // マップチップデータをリセット
    mapChipData_.data.clear();
    mapChipData_.data.resize(kNumBlockVirtical);
    for (std::vector<MapChipType>& mapChipDataLine : mapChipData_.data) {
        mapChipDataLine.resize(kNumBlockHorizontal);
    }
}

void MapChip::LoadMapChipCsv(const std::string& filePath)
{
    // マップチップデータをリセット
    ResetMapChipData();

    // ファイルを開く
    std::ifstream file;
    file.open(filePath);
    assert(file.is_open());

    // マップチップCSV
    std::stringstream mapChipCsv;
    // ファイルの内容を文字列ストリームにコピー
    mapChipCsv << file.rdbuf();
    // ファイルを閉じる
    file.close();

    // CSVからマップチップデータを読み込む
    for (uint32_t i = 0; i < kNumBlockVirtical; ++i) {
        std::string line;
        getline(mapChipCsv, line);

        // i行分の文字列をストリームに変換して解析しやすくする
        std::istringstream line_stream(line);

        for (uint32_t j = 0; j < kNumBlockHorizontal; ++j) {
            std::string word;
            getline(line_stream, word, ',');

            if (mapChipTable.contains(word)) {
                mapChipData_.data[i][j] = mapChipTable[word];
            }
        }
    }
}

MapChipType MapChip::GetMapChipTypeByIndex(uint32_t xIndex, uint32_t yIndex) const
{
    if (xIndex < 0 || kNumBlockHorizontal - 1 < xIndex) {
        return MapChipType::kBlank;
    }
    if (yIndex < 0 || kNumBlockVirtical - 1 < yIndex) {
        return MapChipType::kBlank;
    }

    return mapChipData_.data[yIndex][xIndex];
}

void MapChip::SetMapChipType(uint32_t xIndex, uint32_t yIndex, MapChipType type)
{
    if (xIndex >= kNumBlockHorizontal || yIndex >= kNumBlockVirtical) {
        return;
    }
    mapChipData_.data[yIndex][xIndex] = type;
}

myEngine::Vector3 MapChip::GetMapChipPositionByIndex(uint32_t xIndex, uint32_t yIndex) const
{
    return myEngine::Vector3(kBlockWidth * xIndex, kBlockHeight * (kNumBlockVirtical - 1 - yIndex), 0);
}