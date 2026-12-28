// SPDX-License-Identifier: AGPL-3.0-only
// For FTLC only: virtual functions of classes whose sources trim.py leaves out. No object of them is ever made;
// FTLC still wants the functions, because it lists the classes it has seen at a virtual call.
#include <BRepBlend_AppSurf.hxx>
#include <Graphic3d_CStructure.hxx>
#include <Graphic3d_ClipPlane.hxx>
#include <Graphic3d_HatchStyle.hxx>
#include <Image_SupportedFormats.hxx>
#include <Image_Texture.hxx>
#include <Standard_GUID.hxx>
#include <TDF_AttributeDelta.hxx>
#include <TDataXtd_PatternStd.hxx>
#include <TDataXtd_Presentation.hxx>
#include <TPrsStd_AISPresentation.hxx>

#define NEVER { __builtin_trap(); }
#define TYPE(C) const occ::handle<Standard_Type>& C::DynamicType() const NEVER
#define ATTRIBUTE(C) TYPE(C) occ::handle<TDF_Attribute> C::NewEmpty() const NEVER void C::Restore(const occ::handle<TDF_Attribute>&) NEVER

TYPE(Image_Texture)
TYPE(Image_SupportedFormats)
TYPE(Graphic3d_HatchStyle)
TYPE(Graphic3d_ClipPlane)
TYPE(Graphic3d_CStructure)
ATTRIBUTE(TDataXtd_PatternStd)
ATTRIBUTE(TDataXtd_Presentation)
occ::handle<TDF_Attribute> TDataXtd_Presentation::BackupCopy() const NEVER
const Standard_GUID& TDataXtd_Presentation::ID() const NEVER
ATTRIBUTE(TPrsStd_AISPresentation)
occ::handle<TDF_Attribute> TPrsStd_AISPresentation::BackupCopy() const NEVER
const Standard_GUID& TPrsStd_AISPresentation::ID() const NEVER
void TPrsStd_AISPresentation::AfterAddition() NEVER
void TPrsStd_AISPresentation::BeforeRemoval() NEVER
void TPrsStd_AISPresentation::BeforeForget() NEVER
void TPrsStd_AISPresentation::AfterResume() NEVER
bool TPrsStd_AISPresentation::BeforeUndo(const occ::handle<TDF_AttributeDelta>&, const bool) NEVER
bool TPrsStd_AISPresentation::AfterUndo(const occ::handle<TDF_AttributeDelta>&, const bool) NEVER
double BRepBlend_AppSurf::TolCurveOnSurf(const int) const NEVER
