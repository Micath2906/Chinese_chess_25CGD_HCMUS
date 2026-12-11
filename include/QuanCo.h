#pragma once
#include <SFML/Graphics.hpp>
#include <string>
#include <memory>

class BanCo;

enum class Mau {
    DO,
    DEN,
    HOA
};


class QuanCo {
protected:
    int hang;
    int cot;
    Mau mau;
    bool daBiAn;
    bool dangUp;
    std::string vaiTroUp;
    
public:
    QuanCo(int hang, int cot, Mau mau);
    virtual ~QuanCo() = default;
    
    // Getters
    int getHang() const { return hang; }
    int getCot() const { return cot; }
    Mau getMau() const { return mau; }
    bool getDaBiAn() const { return daBiAn; }
    bool getDangUp() const { return dangUp; }
    const std::string& getVaiTroUp() const { return vaiTroUp; }
    std::string layTenHienTai() const { return (dangUp && !vaiTroUp.empty()) ? vaiTroUp : layTen(); }
    
    // Setters
    virtual void datViTri(int hangMoi, int cotMoi);
    void datDaBiAn(bool trangThai) { daBiAn = trangThai; }
    void datDangUp(bool up) { dangUp = up; }
    void datVaiTroUp(const std::string& vt) { vaiTroUp = vt; }
    
    // Pure virtual functions
    virtual bool kiemTraNuocDi(const BanCo& banCo, int hangMoi, int cotMoi) const = 0;
    virtual std::string layTen() const = 0;
    virtual std::string layKyHieu() const = 0;
    virtual int layGiaTri() const = 0;
    virtual std::shared_ptr<QuanCo> clone() const = 0;
    
    // Virtual functions
    virtual int layDiemViTri() const { return 0; }
    virtual bool laTuong() const { return false; }
    virtual void ve(sf::RenderWindow& window, float x, float y, float kichThuoc) const;
};
